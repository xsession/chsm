#include "chsm.h"
#include "cevent.h"
#include "co_sync.h"
#include "co_sync_functions.h"


static chsm_result_ten s_off(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_window_open(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_window_closed(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_missing(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_off(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I_CANOPEN_RESET:
            sync_reset(self, e_pst);
            break;
    }

    if (sync_allowed(self, e_pst))
    {
        sync_begin(self, e_pst);
        sync_close_window(self, e_pst);
        return chsm_transition(self, s_window_closed);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_window_open(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sync_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sync_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sync_tick(self, e_pst);
            break;
    }

    if (sync_came(self, e_pst))
    {
        sync_open_window(self, e_pst);
        return chsm_transition(self, s_window_open);
    }

    if (sync_window_over(self, e_pst))
    {
        sync_close_window(self, e_pst);
        return chsm_transition(self, s_window_closed);
    }

    if (sync_missing(self, e_pst))
    {
        sync_report_missing(self, e_pst);
        return chsm_transition(self, s_missing);
    }

    if (sync_forbidden(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_window_closed(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sync_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sync_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sync_tick(self, e_pst);
            break;
    }

    if (sync_came(self, e_pst))
    {
        sync_open_window(self, e_pst);
        return chsm_transition(self, s_window_open);
    }

    if (sync_missing(self, e_pst))
    {
        sync_report_missing(self, e_pst);
        return chsm_transition(self, s_missing);
    }

    if (sync_forbidden(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_missing(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sync_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sync_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sync_tick(self, e_pst);
            break;
    }

    if (sync_came(self, e_pst))
    {
        sync_report_back(self, e_pst);
        sync_open_window(self, e_pst);
        return chsm_transition(self, s_window_open);
    }

    if (sync_forbidden(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_sync_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            sync_reset(self, e_pst);
            return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}
