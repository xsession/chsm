#include "chsm.h"
#include "cevent.h"
#include "co_lss.h"
#include "co_lss_slave_functions.h"


static chsm_result_ten s_waiting(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_configuration(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_silent(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_new_rate(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_waiting(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            lss_waiting_frame(self, e_pst);
            break;
    }

    if (lss_to_configuration(self, e_pst))
    {
        return chsm_transition(self, s_configuration);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_configuration(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            lss_configuration_frame(self, e_pst);
            break;
    }

    if (lss_to_waiting(self, e_pst))
    {
        lss_use_node_id(self, e_pst);
        return chsm_transition(self, s_waiting);
    }

    if (lss_bitrate_wanted(self, e_pst))
    {
        lss_tell_bitrate(self, e_pst, 0);
        return chsm_transition(self, s_silent);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_silent(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_SYS_TICK_1ms:
            lss_tick(self, e_pst);
            break;
    }

    if (lss_delay_over(self, e_pst))
    {
        lss_tell_bitrate(self, e_pst, 1);
        return chsm_transition(self, s_new_rate);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_new_rate(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_SYS_TICK_1ms:
            lss_tick(self, e_pst);
            break;
    }

    if (lss_delay_over(self, e_pst))
    {
        return chsm_transition(self, s_configuration);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_lss_slave_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            return chsm_transition(self, s_waiting);
    }

    return chsm_ignored(self);
}
