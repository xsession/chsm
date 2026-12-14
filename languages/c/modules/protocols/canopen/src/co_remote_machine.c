#include "chsm.h"
#include "cevent.h"
#include "co_master.h"
#include "co_remote_functions.h"


static chsm_result_ten s_absent(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_identifying(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_configuring(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_running(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_absent(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            remote_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            remote_tick(self, e_pst);
            break;
    }

    if (remote_retry_due(self, e_pst))
    {
        remote_tell(self, e_pst, CO_REMOTE_IDENTIFYING);
        remote_begin_identity(self, e_pst);
        return chsm_transition(self, s_identifying);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_identifying(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            remote_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            remote_identify(self, e_pst);
            break;
    }

    if (remote_done(self, e_pst))
    {
        remote_tell(self, e_pst, CO_REMOTE_CONFIGURING);
        remote_begin_configuration(self, e_pst);
        return chsm_transition(self, s_configuring);
    }

    if (remote_failed(self, e_pst))
    {
        remote_tell(self, e_pst, CO_REMOTE_WRONG);
        remote_rest(self, e_pst);
        return chsm_transition(self, s_absent);
    }

    if (remote_no_answer(self, e_pst))
    {
        remote_tell(self, e_pst, CO_REMOTE_ABSENT);
        remote_rest(self, e_pst);
        return chsm_transition(self, s_absent);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_configuring(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            remote_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            remote_configure(self, e_pst);
            break;
    }

    if (remote_done(self, e_pst))
    {
        remote_report_running(self, e_pst);
        remote_run(self, e_pst);
        return chsm_transition(self, s_running);
    }

    if (remote_failed(self, e_pst))
    {
        remote_tell(self, e_pst, CO_REMOTE_REFUSED);
        remote_rest(self, e_pst);
        return chsm_transition(self, s_absent);
    }

    if (remote_no_answer(self, e_pst))
    {
        remote_tell(self, e_pst, CO_REMOTE_LOST);
        remote_rest(self, e_pst);
        return chsm_transition(self, s_absent);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_running(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            remote_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            remote_watch(self, e_pst);
            break;
    }

    if (remote_restarted(self, e_pst))
    {
        remote_tell(self, e_pst, CO_REMOTE_IDENTIFYING);
        remote_begin_identity(self, e_pst);
        return chsm_transition(self, s_identifying);
    }

    if (remote_silent(self, e_pst))
    {
        remote_report_lost(self, e_pst);
        remote_rest(self, e_pst);
        return chsm_transition(self, s_absent);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_remote_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            remote_rest(self, e_pst);
            remote_rest(self, e_pst);
            return chsm_transition(self, s_absent);
    }

    return chsm_ignored(self);
}
