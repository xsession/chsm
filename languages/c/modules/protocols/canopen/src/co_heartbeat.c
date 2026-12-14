#include <string.h>
#include "co_heartbeat.h"
#include "co_heartbeat_functions.h"

static uint8_t watched(const co_heartbeat_tst* self)
{
    return (self->watch_u32 >> 16) & 0xFF;
}

static uint16_t allowed(const co_heartbeat_tst* self)
{
    return self->watch_u32 & 0xFFFF;
}

void co_heartbeat_add(co_node_tst* node_pst, co_heartbeat_tst* self, uint32_t default_u32)
{
    memset(self, 0, sizeof *self);
    self->default_u32 = default_u32;
    co_service_add(node_pst, &self->super, co_heartbeat_top);
}

uint32_t co_heartbeat_hook(od_access_tst* access_pst)
{
    uint32_t new_u32;

    if (OD_OP_WRITTEN == access_pst->op_en) co_raise(access_pst->node_pst, SIG_I_CANOPEN_NMT);
    if (OD_OP_CHECK != access_pst->op_en) return 0;

    new_u32 = co_u32(access_pst->data_pu8);
    if ((0 == (new_u32 & 0xFFFF)) || (0 == (new_u32 >> 16))) return 0;
    if ((new_u32 >> 16) > 127) return CO_SDO_ABORT_INVALID_VALUE;

    for (co_service_tst* other_pst = access_pst->node_pst->services_pst; other_pst; other_pst = other_pst->next_pst)
    {
        const co_heartbeat_tst* watch_pst = (const co_heartbeat_tst *)other_pst;

        if ((co_heartbeat_top == other_pst->top_pft) && (watch_pst != access_pst->entry_pst->context_pv) &&
            allowed(watch_pst) && (watched(watch_pst) == (new_u32 >> 16))) return CO_SDO_ABORT_PARAMETER_INCOMPATIBLE;
    }

    return 0;
}

void heartbeat_reset(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_heartbeat_tst *)_self)->watch_u32 = ((co_heartbeat_tst *)_self)->default_u32;
    (void)e_pst;
}

void heartbeat_begin(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_heartbeat_tst* self = (co_heartbeat_tst *)_self;

    self->came_b = false;
    self->timer_u32 = 0;
    self->state_u8 = CO_NMT_STATE_UNKNOWN;
    (void)e_pst;
}

bool heartbeat_wanted(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return allowed((co_heartbeat_tst *)_self) && watched((co_heartbeat_tst *)_self);
}

bool heartbeat_unwanted(chsm_tst *_self, const cevent_tst *e_pst)
{
    return !heartbeat_wanted(_self, e_pst);
}

static void tell(co_heartbeat_tst* self, uint8_t state_u8)
{
    if (state_u8 == self->state_u8) return;
    self->state_u8 = state_u8;
    self->event_st = (co_nmt_event_tst){.super.sig = SIG_CANOPEN_HEARTBEAT, .node_id_u8 = watched(self), .state_u8 = state_u8};
    CRF_EMIT(&self->event_st);
}

void heartbeat_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_heartbeat_tst*   self = (co_heartbeat_tst *)_self;
    uint8_t             data_au8[8];
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!co_frame_is(f_pst, CO_NMT + watched(self)) || (1 != co_frame_dlc(f_pst))) return;

    co_frame_data(f_pst, data_au8);
    tell(self, data_au8[0] & 0x7F);
    /* The boot-up message is not a heartbeat: the node has started anew and is watched from its next one. */
    self->came_b = CO_NMT_STATE_BOOTUP != self->state_u8;
    self->timer_u32 = 0;
}

void heartbeat_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_heartbeat_tst *)_self)->timer_u32++;
    (void)e_pst;
}

bool heartbeat_came(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_heartbeat_tst *)_self)->came_b;
}

bool heartbeat_silent(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_heartbeat_tst *)_self)->timer_u32 >= allowed((co_heartbeat_tst *)_self);
}

bool heartbeat_restarted(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return !((co_heartbeat_tst *)_self)->came_b;
}

void heartbeat_report_lost(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_heartbeat_tst*   self = (co_heartbeat_tst *)_self;
    uint8_t             info_au8[5] = {watched(self)};

    co_error_set(CO_NODE(self), CO_ERR_GUARDING, CO_ERR_REG_COMMUNICATION, info_au8);
    tell(self, CO_NMT_STATE_UNKNOWN);
    self->came_b = false;
    (void)e_pst;
}

void heartbeat_report_back(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_error_clear(CO_NODE(_self), CO_ERR_GUARDING, watched((co_heartbeat_tst *)_self));
    (void)e_pst;
}
