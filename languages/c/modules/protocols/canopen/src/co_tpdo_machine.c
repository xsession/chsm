#include "chsm.h"
#include "cevent.h"
#include "co_pdo.h"
#include "co_tpdo_functions.h"


static chsm_result_ten s_off(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_ready(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_inhibited(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_off(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I_CANOPEN_RESET:
            tpdo_reset(self, e_pst);
            break;
    }

    if (tpdo_enabled(self, e_pst))
    {
        tpdo_begin(self, e_pst);
        return chsm_transition(self, s_ready);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_ready(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            tpdo_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            tpdo_reset(self, e_pst);
            break;

        case SIG_I_CANOPEN_SYNC:
            tpdo_sync(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            tpdo_tick(self, e_pst);
            break;
    }

    if (tpdo_due(self, e_pst))
    {
        tpdo_send(self, e_pst);
        return chsm_transition(self, s_inhibited);
    }

    if (tpdo_disabled(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_inhibited(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            tpdo_frame(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            tpdo_reset(self, e_pst);
            break;

        case SIG_I_CANOPEN_SYNC:
            tpdo_sync(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            tpdo_tick(self, e_pst);
            break;
    }

    if (tpdo_inhibit_over(self, e_pst))
    {
        return chsm_transition(self, s_ready);
    }

    if (tpdo_disabled(self, e_pst))
    {
        return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_tpdo_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            tpdo_reset(self, e_pst);
            return chsm_transition(self, s_off);
    }

    return chsm_ignored(self);
}
