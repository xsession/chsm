#include <string.h>
#include "co_pdo.h"
#include "co_pdo_common.h"
#include "co_sync.h"
#include "co_rpdo_functions.h"

void rpdo_reset(chsm_tst *self, const cevent_tst *e_pst)
{
    co_pdo_reset((co_pdo_tst *)self);
    (void)e_pst;
}

bool rpdo_enabled(chsm_tst *self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return co_pdo_works((co_pdo_tst *)self);
}

bool rpdo_disabled(chsm_tst *self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return !co_pdo_works((co_pdo_tst *)self);
}

void rpdo_begin(chsm_tst *self, const cevent_tst *e_pst)
{
    co_pdo_begin((co_pdo_tst *)self);
    (void)e_pst;
}

static void tell(co_pdo_tst* self, signal_t sig)
{
    self->event_st.super.sig = sig;
    self->event_st.number_u16 = self->par_st.number_u16;
    CRF_EMIT(&self->event_st);
}

static void apply(co_pdo_tst* self)
{
    uint8_t at_u8 = 0;

    for (uint8_t i = 0; i < self->par_st.map_count_u8; i++)
    {
        const od_entry_tst*   entry_pst = self->entries_apst[i];
        od_access_tst   access_st = {.data_pu8 = self->data_au8 + at_u8, .size_u32 = co_pdo_bytes(self->par_st.map_au32[i])};

        if (entry_pst && !od_hook(CO_NODE(self), entry_pst, &access_st, OD_OP_CHECK))
        {
            od_put(entry_pst, 0, self->data_au8 + at_u8, entry_pst->size_u32);
            od_hook(CO_NODE(self), entry_pst, &access_st, OD_OP_WRITTEN);
        }
        at_u8 += co_pdo_bytes(self->par_st.map_au32[i]);
    }
    tell(self, SIG_CANOPEN_RPDO);
}

void rpdo_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_pdo_tst* self = (co_pdo_tst *)_self;
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!co_frame_is(f_pst, self->par_st.cob_id_u32)) return;
    if (co_frame_dlc(f_pst) < self->size_u8)
    {
        uint8_t info_au8[5] = {(uint8_t)self->par_st.number_u16};

        co_error_set(CO_NODE(self), CO_ERR_PDO_LENGTH, CO_ERR_REG_COMMUNICATION, info_au8);
        return;
    }
    co_error_clear(CO_NODE(self), CO_ERR_PDO_LENGTH, (uint8_t)self->par_st.number_u16);

    self->event_timer_u32 = 0;
    self->requested_b = true;                       /* something came */
    if ((self->par_st.type_u8 <= 240) && !co_sync_window_open(CO_NODE(self))) return;
    co_frame_data(f_pst, self->data_au8);
    if (self->par_st.type_u8 <= 240)
    {
        self->received_b = true;
    }
    else
    {
        apply(self);
    }
}

void rpdo_sync(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_pdo_tst* self = (co_pdo_tst *)_self;

    if (self->received_b && (self->par_st.type_u8 <= 240)) apply(self);
    self->received_b = false;
    (void)e_pst;
}

void rpdo_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_pdo_tst *)_self)->event_timer_u32++;
    (void)e_pst;
}

bool rpdo_came(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_pdo_tst *)_self)->requested_b;
}

void rpdo_watch(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_pdo_tst *)_self)->requested_b = false;
    (void)e_pst;
}

bool rpdo_deadline_over(chsm_tst *_self, const cevent_tst *e_pst)
{
    const co_pdo_tst* self = (co_pdo_tst *)_self;

    (void)e_pst;
    return self->par_st.event_ms_u16 && (self->event_timer_u32 >= self->par_st.event_ms_u16);
}

void rpdo_report_late(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_pdo_tst* self = (co_pdo_tst *)_self;
    uint8_t     info_au8[5] = {(uint8_t)self->par_st.number_u16};

    self->requested_b = false;
    co_error_set(CO_NODE(self), CO_ERR_RPDO_TIMEOUT, CO_ERR_REG_COMMUNICATION, info_au8);
    tell(self, SIG_CANOPEN_RPDO_LATE);
    (void)e_pst;
}

void rpdo_report_back(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_error_clear(CO_NODE(_self), CO_ERR_RPDO_TIMEOUT, (uint8_t)((co_pdo_tst *)_self)->par_st.number_u16);
    (void)e_pst;
}
