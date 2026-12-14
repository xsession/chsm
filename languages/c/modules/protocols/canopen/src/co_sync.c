#include <string.h>
#include "co_sync.h"
#include "co_sync_functions.h"

void co_sync_add(co_node_tst* node_pst, co_sync_tst* self, const co_sync_par_tst* defaults_pst)
{
    memset(self, 0, sizeof *self);
    self->defaults_pst = defaults_pst;
    node_pst->sync_pst = self;
    co_service_add(node_pst, &self->super, co_sync_top);
}

static bool produces(const co_sync_tst* self)
{
    return (self->par_st.cob_id_u32 & CO_COB_FLAG30) && self->par_st.period_us_u32;
}

bool co_sync_counts(const co_node_tst* node_pst)
{
    return node_pst->sync_pst && node_pst->sync_pst->par_st.overflow_u8;
}

bool co_sync_window_open(const co_node_tst* node_pst)
{
    return (NULL == node_pst->sync_pst) || (0 == node_pst->sync_pst->par_st.window_us_u32) || node_pst->sync_pst->window_open_b;
}

uint32_t co_sync_par_hook(od_access_tst* access_pst)
{
    co_sync_tst*    self = access_pst->entry_pst->context_pv;
    uint16_t        index_u16 = (access_pst->entry_pst->mlx_u32 >> 8) & 0xFFFF;

    if (OD_OP_WRITTEN == access_pst->op_en) self->timer_us_u32 = 0;
    if (OD_OP_CHECK != access_pst->op_en) return 0;

    if (0x1005 == index_u16)
    {
        uint32_t new_u32 = co_u32(access_pst->data_pu8);

        if (new_u32 & CO_COB_EXTENDED) return CO_SDO_ABORT_INVALID_VALUE;
        /* the identifier changes only while the node does not produce */
        if ((self->par_st.cob_id_u32 & CO_COB_FLAG30) && (new_u32 & CO_COB_FLAG30) &&
            (CO_COB_ID(new_u32) != CO_COB_ID(self->par_st.cob_id_u32))) return CO_SDO_ABORT_INVALID_VALUE;
    }
    else if (0x1019 == index_u16)
    {
        if (self->par_st.period_us_u32) return CO_SDO_ABORT_STATE_STORE_ERROR;
        if ((1 == access_pst->data_pu8[0]) || (access_pst->data_pu8[0] > 240)) return CO_SDO_ABORT_INVALID_VALUE;
    }

    return 0;
}

void sync_reset(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sync_tst* self = (co_sync_tst *)_self;

    self->par_st = *self->defaults_pst;
    self->timer_us_u32 = 0;
    self->came_b = false;
    CO_NODE(self)->sync_counter_u8 = 0;
    (void)e_pst;
}

static void came(co_sync_tst* self)
{
    self->came_b = true;
    self->timer_us_u32 = 0;
    self->event_st = (co_sync_event_tst){.super.sig = SIG_CANOPEN_SYNC, .counter_u8 = CO_NODE(self)->sync_counter_u8};
    co_raise(CO_NODE(self), SIG_I_CANOPEN_SYNC);
    CRF_EMIT(&self->event_st);
}

void sync_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sync_tst*    self = (co_sync_tst *)_self;
    uint8_t         data_au8[8];
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (produces(self) || !co_frame_is(f_pst, self->par_st.cob_id_u32 & ~CO_COB_INVALID)) return;
    if (co_frame_dlc(f_pst) != (self->par_st.overflow_u8 ? 1 : 0))
    {
        co_error_set(CO_NODE(self), CO_ERR_SYNC_LENGTH, CO_ERR_REG_COMMUNICATION, NULL);
        if (0 == co_frame_dlc(f_pst)) return;
    }
    co_frame_data(f_pst, data_au8);
    CO_NODE(self)->sync_counter_u8 = co_frame_dlc(f_pst) ? data_au8[0] : 0;
    came(self);
}

void sync_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sync_tst* self = (co_sync_tst *)_self;

    (void)e_pst;
    self->timer_us_u32 += 1000;
    if (produces(self) && (self->timer_us_u32 >= self->par_st.period_us_u32))
    {
        uint8_t next_u8 = CO_NODE(self)->sync_counter_u8 % (self->par_st.overflow_u8 ? self->par_st.overflow_u8 : 1) + 1;

        if (co_send_frame(self, CO_COB_ID(self->par_st.cob_id_u32), &next_u8, self->par_st.overflow_u8 ? 1 : 0))
        {
            CO_NODE(self)->sync_counter_u8 = self->par_st.overflow_u8 ? next_u8 : 0;
            came(self);
        }
    }
}

bool sync_allowed(chsm_tst *self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return co_is_talking(CO_NODE(self));
}

bool sync_forbidden(chsm_tst *self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return !co_is_talking(CO_NODE(self));
}

void sync_begin(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sync_tst* self = (co_sync_tst *)_self;

    self->timer_us_u32 = 0;
    self->came_b = false;
    CO_NODE(self)->sync_counter_u8 = 0;
    (void)e_pst;
}

bool sync_came(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_sync_tst *)_self)->came_b;
}

void sync_open_window(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_sync_tst *)_self)->came_b = false;
    ((co_sync_tst *)_self)->window_open_b = true;
    (void)e_pst;
}

void sync_close_window(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_sync_tst *)_self)->window_open_b = false;
    (void)e_pst;
}

bool sync_window_over(chsm_tst *_self, const cevent_tst *e_pst)
{
    const co_sync_tst* self = (co_sync_tst *)_self;

    (void)e_pst;
    return self->par_st.window_us_u32 && (self->timer_us_u32 > self->par_st.window_us_u32);
}

/* A consumer that knows the period notices when one and a half of them pass without a SYNC. */
bool sync_missing(chsm_tst *_self, const cevent_tst *e_pst)
{
    const co_sync_tst* self = (co_sync_tst *)_self;

    (void)e_pst;
    return self->par_st.period_us_u32 && !produces(self) &&
           (self->timer_us_u32 > self->par_st.period_us_u32 + self->par_st.period_us_u32 / 2 + 1000);
}

void sync_report_missing(chsm_tst *self, const cevent_tst *e_pst)
{
    co_error_set(CO_NODE(self), CO_ERR_COMMUNICATION, CO_ERR_REG_COMMUNICATION, NULL);
    (void)e_pst;
}

void sync_report_back(chsm_tst *self, const cevent_tst *e_pst)
{
    co_error_clear(CO_NODE(self), CO_ERR_COMMUNICATION, 0);
    (void)e_pst;
}
