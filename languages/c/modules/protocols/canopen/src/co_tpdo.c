#include <string.h>
#include "co_pdo.h"
#include "co_pdo_common.h"
#include "co_sync.h"
#include "co_tpdo_functions.h"

void tpdo_reset(chsm_tst *self, const cevent_tst *e_pst)
{
    co_pdo_reset((co_pdo_tst *)self);
    (void)e_pst;
}

bool tpdo_enabled(chsm_tst *self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return co_pdo_works((co_pdo_tst *)self);
}

bool tpdo_disabled(chsm_tst *self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return !co_pdo_works((co_pdo_tst *)self);
}

static void sample(co_pdo_tst* self, uint8_t* data_pu8)
{
    uint8_t at_u8 = 0;

    for (uint8_t i = 0; i < self->par_st.map_count_u8; i++)
    {
        od_access_tst access_st = {.size_u32 = self->entries_apst[i]->size_u32};

        od_hook(CO_NODE(self), self->entries_apst[i], &access_st, OD_OP_READ);
        od_get(self->entries_apst[i], 0, data_pu8 + at_u8, self->entries_apst[i]->size_u32);
        at_u8 += (uint8_t)self->entries_apst[i]->size_u32;
    }
}

static bool event_driven(const co_pdo_tst* self)
{
    return self->par_st.type_u8 >= 254;
}

void tpdo_begin(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_pdo_tst* self = (co_pdo_tst *)_self;

    co_pdo_begin(self);
    self->requested_b = event_driven(self);         /* everybody gets the first values */
    self->inhibit_timer_u32 = 0;
    (void)e_pst;
}

void co_tpdo_request(co_pdo_tst* self)
{
    self->requested_b = true;
}

void tpdo_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_pdo_tst* self = (co_pdo_tst *)_self;
    uint8_t     data_au8[8];

    if (self->inhibit_timer_u32) self->inhibit_timer_u32 -= (self->inhibit_timer_u32 < 10) ? self->inhibit_timer_u32 : 10;

    if (event_driven(self) && self->par_st.event_ms_u16 && (++self->event_timer_u32 >= self->par_st.event_ms_u16))
    {
        self->requested_b = true;
    }
    if (self->on_change_b && !self->requested_b && (event_driven(self) || (0 == self->par_st.type_u8)))
    {
        sample(self, data_au8);
        self->requested_b = 0 != memcmp(data_au8, self->data_au8, self->size_u8);
    }
    (void)e_pst;
}

void tpdo_sync(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_pdo_tst* self = (co_pdo_tst *)_self;
    uint8_t     type_u8 = self->par_st.type_u8;

    (void)e_pst;
    if (252 == type_u8)
    {
        sample(self, self->data_au8);
        self->received_b = true;                    /* waits for the remote request */
        return;
    }
    if (0 == type_u8)
    {
        if (self->requested_b) tpdo_send(_self, e_pst);
        return;
    }
    if (type_u8 > 240) return;

    if (self->wait_start_b && co_sync_counts(CO_NODE(self)))
    {
        if (CO_NODE(self)->sync_counter_u8 != self->par_st.sync_start_u8) return;
        self->wait_start_b = false;
        self->sync_count_u8 = type_u8 - 1;
    }
    if (++self->sync_count_u8 >= type_u8)
    {
        self->sync_count_u8 = 0;
        tpdo_send(_self, e_pst);
    }
}

void tpdo_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_pdo_tst* self = (co_pdo_tst *)_self;
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!co_frame_rtr(f_pst) || (co_frame_id(f_pst) != CO_COB_ID(self->par_st.cob_id_u32)) ||
        (self->par_st.cob_id_u32 & CO_COB_FLAG30)) return;

    if (252 == self->par_st.type_u8)
    {
        if (self->received_b) co_send_frame(self, CO_COB_ID(self->par_st.cob_id_u32), self->data_au8, self->size_u8);
        return;
    }
    tpdo_send(_self, e_pst);
}

bool tpdo_due(chsm_tst *_self, const cevent_tst *e_pst)
{
    const co_pdo_tst* self = (co_pdo_tst *)_self;

    (void)e_pst;
    return self->requested_b && event_driven(self);
}

bool tpdo_inhibit_over(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return 0 == ((co_pdo_tst *)_self)->inhibit_timer_u32;
}

void tpdo_send(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_pdo_tst* self = (co_pdo_tst *)_self;

    (void)e_pst;
    sample(self, self->data_au8);
    self->requested_b = !co_send_frame(self, CO_COB_ID(self->par_st.cob_id_u32), self->data_au8, self->size_u8);
    if (!self->requested_b)
    {
        self->event_timer_u32 = 0;
        self->inhibit_timer_u32 = self->par_st.inhibit_100us_u16;
    }
}
