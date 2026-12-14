#include "chsm.h"
#include "cevent.h"
#include "co_sdo_client.h"
#include "co_sdo_client_functions.h"


static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_download(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_download_segments(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_download(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_sending(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_download_end(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_upload(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_upload_segments(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_upload(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_receiving(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_block_upload_end(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;
    }

    if (client_asked(self, e_pst, CO_SDO_DL))
    {
        client_begin(self, e_pst, CO_SDO_DL);
        return chsm_transition(self, s_download);
    }

    if (client_asked(self, e_pst, CO_SDO_DL_BLOCK))
    {
        client_begin(self, e_pst, CO_SDO_DL_BLOCK);
        return chsm_transition(self, s_block_download);
    }

    if (client_asked(self, e_pst, CO_SDO_UL))
    {
        client_begin(self, e_pst, CO_SDO_UL);
        return chsm_transition(self, s_upload);
    }

    if (client_asked(self, e_pst, CO_SDO_UL_BLOCK))
    {
        client_begin(self, e_pst, CO_SDO_UL_BLOCK);
        return chsm_transition(self, s_block_upload);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_download(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_dl_begun(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_tick(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_DL_SEGMENT))
    {
        client_begin(self, e_pst, CO_SDO_DL_SEGMENT);
        return chsm_transition(self, s_download_segments);
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_download_segments(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_dl_segment(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_tick(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_download(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_dl_block_begun(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_tick(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_DL_BLOCK_SEND))
    {
        client_begin(self, e_pst, CO_SDO_DL_BLOCK_SEND);
        return chsm_transition(self, s_block_sending);
    }

    if (client_next(self, e_pst, CO_SDO_DL))
    {
        client_begin(self, e_pst, CO_SDO_DL);
        return chsm_transition(self, s_download);
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_sending(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_dl_block_ack(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_burst(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_DL_BLOCK_END))
    {
        client_begin(self, e_pst, CO_SDO_DL_BLOCK_END);
        return chsm_transition(self, s_block_download_end);
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_download_end(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_dl_block_ended(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_tick(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_upload(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_ul_begun(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_tick(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_UL_SEGMENT))
    {
        client_begin(self, e_pst, CO_SDO_UL_SEGMENT);
        return chsm_transition(self, s_upload_segments);
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_upload_segments(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_ul_segment(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_tick(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_upload(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_ul_block_begun(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_tick(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_UL_SEGMENT))
    {
        client_begin(self, e_pst, CO_SDO_UL_SEGMENT);
        return chsm_transition(self, s_upload_segments);
    }

    if (client_next(self, e_pst, CO_SDO_UL))
    {
        client_begin(self, e_pst, CO_SDO_UL);
        return chsm_transition(self, s_upload);
    }

    if (client_next(self, e_pst, CO_SDO_UL_BLOCK_RECEIVE))
    {
        client_begin(self, e_pst, CO_SDO_UL_BLOCK_RECEIVE);
        return chsm_transition(self, s_block_receiving);
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_receiving(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_ul_block_segment(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_tick(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_UL_BLOCK_END))
    {
        client_begin(self, e_pst, CO_SDO_UL_BLOCK_END);
        return chsm_transition(self, s_block_upload_end);
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_block_upload_end(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_CAN_FRAME:
            client_ul_block_ended(self, e_pst);
            break;

        case SIG_I_CANOPEN_RESET:
            client_reset(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            client_tick(self, e_pst);
            break;
    }

    if (client_next(self, e_pst, CO_SDO_IDLE))
    {
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_timeout(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_TIMEOUT);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (client_may_not_talk(self, e_pst))
    {
        client_cancel(self, e_pst, CO_SDO_ABORT_STATE_STORE_ERROR);
        client_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}


chsm_result_ten co_sdo_client_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            client_reset(self, e_pst);
            client_rest(self, e_pst);
            return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}
