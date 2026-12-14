#include "chsm.h"
#include "cevent.h"
#include "co_emcy.h"
#include "co_emcy_functions.h"


static chsm_result_ten s_ready(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_inhibited(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_ready(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            emcy_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            emcy_reset(self, e_pst);
            break;
    }

    if (emcy_waiting(self, e_pst))
    {
        emcy_send(self, e_pst);
        return chsm_transition(self, s_inhibited);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_inhibited(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            emcy_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            emcy_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            emcy_tick(self, e_pst);
            break;
    }

    if (emcy_inhibit_over(self, e_pst))
    {
        return chsm_transition(self, s_ready);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_emcy_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            emcy_reset(self, e_pst);
            return chsm_transition(self, s_ready);
    }

    return chsm_ignored(self);
}
