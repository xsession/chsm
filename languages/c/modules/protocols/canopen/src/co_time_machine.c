#include "chsm.h"
#include "cevent.h"
#include "co_time.h"
#include "co_time_functions.h"


static chsm_result_ten s_unset(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_set(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_unset(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            time_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            time_reset(self, e_pst);
            break;
    }

    if (time_is_set(self, e_pst))
    {
        return chsm_transition(self, s_set);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_set(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            time_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            time_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            time_tick(self, e_pst);
            break;
    }

    return chsm_ignored(self);
}


chsm_result_ten co_time_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            time_reset(self, e_pst);
            return chsm_transition(self, s_unset);
    }

    return chsm_ignored(self);
}
