#include "chsm.h"
#include "cevent.h"
#include "co_heartbeat.h"
#include "co_heartbeat_functions.h"


static chsm_result_ten s_off(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_unknown(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_alive(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_lost(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_off(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I_CANOPEN_RESET:
            heartbeat_reset(self, e_pst);
            break;
    }

    if (heartbeat_wanted(self, e_pst))
    {
        heartbeat_begin(self, e_pst);
        return chsm_transition(self, s_unknown);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_unknown(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            heartbeat_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            heartbeat_reset(self, e_pst);
            break;
    }

    if (heartbeat_came(self, e_pst))
    {
        return chsm_transition(self, s_alive);
    }

    if (heartbeat_unwanted(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_alive(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            heartbeat_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            heartbeat_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            heartbeat_tick(self, e_pst);
            break;
    }

    if (heartbeat_restarted(self, e_pst))
    {
        return chsm_transition(self, s_unknown);
    }

    if (heartbeat_silent(self, e_pst))
    {
        heartbeat_report_lost(self, e_pst);
        return chsm_transition(self, s_lost);
    }

    if (heartbeat_unwanted(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_lost(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            heartbeat_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            heartbeat_reset(self, e_pst);
            break;
    }

    if (heartbeat_came(self, e_pst))
    {
        heartbeat_report_back(self, e_pst);
        return chsm_transition(self, s_alive);
    }

    if (heartbeat_unwanted(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_heartbeat_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            heartbeat_reset(self, e_pst);
            return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}
