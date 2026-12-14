#include <string.h>
#include "co_time.h"
#include "co_time_functions.h"

#define MS_PER_DAY 86400000u

void co_time_add(co_node_tst* node_pst, co_time_tst* self, uint32_t default_u32, uint32_t period_ms_u32)
{
    memset(self, 0, sizeof *self);
    self->default_u32 = default_u32;
    self->period_ms_u32 = period_ms_u32;
    co_service_add(node_pst, &self->super, co_time_top);
}

void co_time_set(co_time_tst* self, co_time_of_day_tst time_st)
{
    self->now_st = time_st;
    self->set_b = true;
    self->timer_u32 = self->period_ms_u32;          /* tell the others at once */
}

uint32_t co_time_hook(od_access_tst* access_pst)
{
    if ((OD_OP_CHECK == access_pst->op_en) && (co_u32(access_pst->data_pu8) & CO_COB_EXTENDED)) return CO_SDO_ABORT_INVALID_VALUE;
    return 0;
}

void time_reset(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_time_tst *)_self)->cob_id_u32 = ((co_time_tst *)_self)->default_u32;
    (void)e_pst;
}

void time_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_time_tst*    self = (co_time_tst *)_self;
    uint8_t         data_au8[8];
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!(self->cob_id_u32 & CO_COB_INVALID) || !co_frame_is(f_pst, CO_COB_ID(self->cob_id_u32)) ||
        (6 != co_frame_dlc(f_pst)) || !co_is_talking(CO_NODE(self))) return;

    co_frame_data(f_pst, data_au8);
    self->now_st = (co_time_of_day_tst){.ms_u32 = co_u32(data_au8) & 0x0FFFFFFF, .days_u16 = co_u16(data_au8 + 4)};
    self->set_b = true;
    self->event_st = (co_time_event_tst){.super.sig = SIG_CANOPEN_TIME, .time_st = self->now_st};
    CRF_EMIT(&self->event_st);
}

bool time_is_set(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_time_tst *)_self)->set_b;
}

void time_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_time_tst*    self = (co_time_tst *)_self;
    uint8_t         data_au8[6];

    (void)e_pst;
    if (++self->now_st.ms_u32 >= MS_PER_DAY)
    {
        self->now_st.ms_u32 = 0;
        self->now_st.days_u16++;
    }

    if (!(self->cob_id_u32 & CO_COB_FLAG30) || (0 == self->period_ms_u32) || !co_is_talking(CO_NODE(self))) return;
    if (++self->timer_u32 < self->period_ms_u32) return;

    co_put_u32(data_au8, self->now_st.ms_u32);
    co_put_u16(data_au8 + 4, self->now_st.days_u16);
    if (co_send_frame(self, CO_COB_ID(self->cob_id_u32), data_au8, 6)) self->timer_u32 = 0;
}
