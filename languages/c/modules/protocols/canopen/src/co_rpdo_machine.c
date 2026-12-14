#include "chsm.h"
#include "cevent.h"
#include "co_pdo.h"
#include "co_rpdo_functions.h"


static chsm_result_ten s_off(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_waiting(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_watched(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_late(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_off(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I_CANOPEN_RESET:
            rpdo_reset(self, e_pst);
            break;
    }

    if (rpdo_enabled(self, e_pst))
    {
        rpdo_begin(self, e_pst);
        return chsm_transition(self, s_waiting);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_waiting(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            rpdo_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            rpdo_reset(self, e_pst);
            break;

        case SIG_I_CANOPEN_SYNC:
            rpdo_sync(self, e_pst);
            break;
    }

    if (rpdo_came(self, e_pst))
    {
        rpdo_watch(self, e_pst);
        return chsm_transition(self, s_watched);
    }

    if (rpdo_disabled(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_watched(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            rpdo_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            rpdo_reset(self, e_pst);
            break;

        case SIG_I_CANOPEN_SYNC:
            rpdo_sync(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            rpdo_tick(self, e_pst);
            break;
    }

    if (rpdo_deadline_over(self, e_pst))
    {
        rpdo_report_late(self, e_pst);
        return chsm_transition(self, s_late);
    }

    if (rpdo_disabled(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_late(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            rpdo_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            rpdo_reset(self, e_pst);
            break;

        case SIG_I_CANOPEN_SYNC:
            rpdo_sync(self, e_pst);
            break;
    }

    if (rpdo_came(self, e_pst))
    {
        rpdo_report_back(self, e_pst);
        rpdo_watch(self, e_pst);
        return chsm_transition(self, s_watched);
    }

    if (rpdo_disabled(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_rpdo_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            rpdo_reset(self, e_pst);
            return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}
