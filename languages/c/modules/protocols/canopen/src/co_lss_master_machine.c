#include "chsm.h"
#include "cevent.h"
#include "co_lss.h"
#include "co_lss_master_functions.h"


static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_asking(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_scanning(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
    }

    if (lssm_asked(self, e_pst))
    {
        lssm_ask(self, e_pst);
        return chsm_transition(self, s_asking);
    }

    if (lssm_scan_asked(self, e_pst))
    {
        lssm_scan_begin(self, e_pst);
        return chsm_transition(self, s_scanning);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_asking(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            lssm_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            lssm_tick(self, e_pst);
            break;
    }

    if (lssm_answered(self, e_pst))
    {
        lssm_done(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (lssm_time_over(self, e_pst))
    {
        lssm_done(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_scanning(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            lssm_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            lssm_scan_tick(self, e_pst);
            break;
    }

    if (lssm_scan_ended(self, e_pst))
    {
        lssm_done(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_lss_master_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}
