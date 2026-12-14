#include "chsm.h"
#include "cevent.h"
#include "canopen.h"
#include "canopen_functions.h"


static chsm_result_ten s_unconfigured(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_preoperational(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_operational(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_stopped(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_unconfigured(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            co_node_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            co_node_tick(self, e_pst);
            break;
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_RESET_COMM))
    {
        co_reset_communication(self, e_pst);
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_preoperational(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            co_node_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            co_node_tick(self, e_pst);
            break;
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_START))
    {
        co_enter(self, e_pst, CO_NMT_STATE_OPERATIONAL);
        return chsm_transition(self, s_operational);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_PREOP))
    {
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_STOP))
    {
        co_enter(self, e_pst, CO_NMT_STATE_STOPPED);
        return chsm_transition(self, s_stopped);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_RESET_COMM))
    {
        co_reset_communication(self, e_pst);
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_RESET))
    {
        co_request_reset(self, e_pst);
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    if (co_without_node_id(self, e_pst))
    {
        co_enter(self, e_pst, CO_NMT_STATE_BOOTUP);
        return chsm_transition(self, s_unconfigured);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_operational(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            co_node_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            co_node_tick(self, e_pst);
            break;
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_START))
    {
        co_enter(self, e_pst, CO_NMT_STATE_OPERATIONAL);
        return chsm_transition(self, s_operational);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_PREOP))
    {
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_STOP))
    {
        co_enter(self, e_pst, CO_NMT_STATE_STOPPED);
        return chsm_transition(self, s_stopped);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_RESET_COMM))
    {
        co_reset_communication(self, e_pst);
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_RESET))
    {
        co_request_reset(self, e_pst);
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    if (co_without_node_id(self, e_pst))
    {
        co_enter(self, e_pst, CO_NMT_STATE_BOOTUP);
        return chsm_transition(self, s_unconfigured);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_stopped(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            co_node_frame(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            co_node_tick(self, e_pst);
            break;
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_START))
    {
        co_enter(self, e_pst, CO_NMT_STATE_OPERATIONAL);
        return chsm_transition(self, s_operational);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_PREOP))
    {
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_STOP))
    {
        co_enter(self, e_pst, CO_NMT_STATE_STOPPED);
        return chsm_transition(self, s_stopped);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_RESET_COMM))
    {
        co_reset_communication(self, e_pst);
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    if (co_commanded(self, e_pst, CO_NMT_CMD_RESET))
    {
        co_request_reset(self, e_pst);
        co_enter(self, e_pst, CO_NMT_STATE_PREOP);
        return chsm_transition(self, s_preoperational);
    }

    if (co_without_node_id(self, e_pst))
    {
        co_enter(self, e_pst, CO_NMT_STATE_BOOTUP);
        return chsm_transition(self, s_unconfigured);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_node_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            co_node_init(self, e_pst);
            co_enter(self, e_pst, CO_NMT_STATE_PREOP);
            return chsm_transition(self, s_preoperational);
    }

    return chsm_ignored(self);
}
