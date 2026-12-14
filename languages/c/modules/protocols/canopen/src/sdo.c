#include "chsm.h"
#include "cevent.h"
#include "canopen.h"
#include "sdo.h"
#include "sdo_functions.h"


static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_segmented_dl(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_segmented_ul(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_dl(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_dl_end(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_ul_start(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_ul(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_ul_end(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sdo_request(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sdo_reset(self, e_pst);
            break;
    }

    if (sdo_next(self, e_pst, SDO_IDLE))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_dl);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_UL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_ul);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_dl);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL_START))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_ul_start);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_segmented_dl(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sdo_dl_segment(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sdo_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sdo_tick(self, e_pst);
            break;
    }

    if (sdo_timeout(self, e_pst))
    {
        sdo_abort_transfer(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_IDLE))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_dl);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_UL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_ul);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_dl);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL_START))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_ul_start);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_segmented_ul(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sdo_ul_segment(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sdo_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sdo_tick(self, e_pst);
            break;
    }

    if (sdo_timeout(self, e_pst))
    {
        sdo_abort_transfer(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_IDLE))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_dl);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_UL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_ul);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_dl);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL_START))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_ul_start);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_dl(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sdo_dl_subblock(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sdo_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sdo_tick(self, e_pst);
            break;
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_DL_END))
    {
        return chsm_transition(self, s_block_dl_end);
    }

    if (sdo_timeout(self, e_pst))
    {
        sdo_abort_transfer(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_IDLE))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_dl);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_UL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_ul);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_dl);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL_START))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_ul_start);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_dl_end(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sdo_dl_block_end(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sdo_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sdo_tick(self, e_pst);
            break;
    }

    if (sdo_timeout(self, e_pst))
    {
        sdo_abort_transfer(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_IDLE))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_dl);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_UL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_ul);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_dl);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL_START))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_ul_start);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_ul_start(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sdo_ul_block_start(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sdo_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sdo_tick(self, e_pst);
            break;
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL))
    {
        return chsm_transition(self, s_block_ul);
    }

    if (sdo_timeout(self, e_pst))
    {
        sdo_abort_transfer(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_IDLE))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_dl);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_UL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_ul);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_dl);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL_START))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_ul_start);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_ul(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sdo_ul_block_ack(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sdo_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sdo_ul_burst(self, e_pst);
            break;
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL_END))
    {
        return chsm_transition(self, s_block_ul_end);
    }

    if (sdo_timeout(self, e_pst))
    {
        sdo_abort_transfer(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_IDLE))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_dl);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_UL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_ul);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_dl);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL_START))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_ul_start);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_ul_end(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            sdo_ul_block_end(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            sdo_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sdo_tick(self, e_pst);
            break;
    }

    if (sdo_timeout(self, e_pst))
    {
        sdo_abort_transfer(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_IDLE))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_dl);
    }

    if (sdo_next(self, e_pst, SDO_SEGMENTED_UL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_segmented_ul);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_DL))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_dl);
    }

    if (sdo_next(self, e_pst, SDO_BLOCK_UL_START))
    {
        sdo_enter(self, e_pst);
        return chsm_transition(self, s_block_ul_start);
    }

    return chsm_ignored(self);
}


chsm_result_ten sdo_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            sdo_reset(self, e_pst);
            sdo_enter(self, e_pst);
            return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}
