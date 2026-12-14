#include "chsm.h"
#include "cevent.h"
#include "canopen.h"
#include "co_guarding_functions.h"


static chsm_result_ten s_ng_inactive(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_ng_active(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_ng_inactive(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            co_guarding_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            co_guarding_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            co_guarding_tick(self, e_pst);
            break;
    }

    if (co_guarding_asked(self, e_pst))
    {
        co_guarding_begins(self, e_pst);
        return chsm_transition(self, s_ng_active);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_ng_active(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            co_guarding_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            co_guarding_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            co_guarding_tick(self, e_pst);
            break;
    }

    if (co_guarding_silent(self, e_pst))
    {
        co_guarding_lost(self, e_pst);
        return chsm_transition(self, s_ng_inactive);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_guarding_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            co_guarding_reset(self, e_pst);
            return chsm_transition(self, s_ng_inactive);
    }

    return chsm_ignored(self);
}
