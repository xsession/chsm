#include "chsm.h"
#include "cevent.h"
#include "i2c_master_functions.h"
#include "i2c_master.h"

#include "chsm_cfg.h"
#ifndef CHSM_CFG_NO_DEBUG
#include <string.h>
#ifdef CHSM_BUILD_TESTS
#include <stdio.h>
#endif

char i2c_master_debug_state_ac[20];

void i2c_master_debug_log_func(chsm_tst *self, const cevent_tst *e_pst, const char *trans_name, const char *state_func)
{
    (void)self;
    (void)e_pst;
#ifdef CHSM_BUILD_TESTS
    printf("i2c_master_%s --%s-->\n", state_func, trans_name);
#else
    (void)trans_name;
    strncpy(i2c_master_debug_state_ac, state_func, sizeof(i2c_master_debug_state_ac) - 1);
#endif
}
#endif

static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_write(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_read(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_wr_write(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_wr_read(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_scan_idle(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_scan_write(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_i2c_master_reset_slave_comm(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_reset_periph(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_BUS_SCAN:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_BUS_SCAN", __func__);
#endif
            scan_init(self, e_pst);
            chsm_recall(self, e_pst);
            return chsm_transition(self, s_scan_idle);

        case SIG_I2C_R_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_R_TRANSACTION", __func__);
#endif
            store_transaction_info(self, e_pst);
            i2c_master_start_rx(self, e_pst);
            return chsm_transition(self, s_read);

        case SIG_I2C_RESET_PERIPH:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_RESET_PERIPH", __func__);
#endif
            i2c_master_reset_periph(self, e_pst);
            return chsm_transition(self, s_reset_periph);

        case SIG_I2C_RESET_SLAVE_COMM:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_RESET_SLAVE_COMM", __func__);
#endif
            i2c_master_reset_slave_comm(self, e_pst);
            return chsm_transition(self, s_i2c_master_reset_slave_comm);

        case SIG_I2C_W_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_W_TRANSACTION", __func__);
#endif
            store_transaction_info(self, e_pst);
            i2c_master_start_tx(self, e_pst);
            return chsm_transition(self, s_write);

        case SIG_I2C_WR_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WR_TRANSACTION", __func__);
#endif
            store_transaction_info(self, e_pst);
            i2c_master_start_tx(self, e_pst);
            return chsm_transition(self, s_wr_write);

        case SIG_SYS_TICK_1ms:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_SYS_TICK_1ms", __func__);
#endif
            i2c_1ms_callback(self, e_pst);
            break;
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_write(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_DEFER_QUEUE_OVERFLOW:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_DEFER_QUEUE_OVERFLOW", __func__);
#endif
            i2c_master_clear_defer_queue(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_QUEUE_OVERFLOW:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_QUEUE_OVERFLOW", __func__);
#endif
            i2c_master_clear_queue(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_R_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_R_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_READ_FAIL:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_READ_FAIL", __func__);
#endif
            i2c_master_send_fail_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_W_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_W_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_WR_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WR_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_WRITE_FAIL:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WRITE_FAIL", __func__);
#endif
            i2c_master_send_fail_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_WRITE_SUCCESS:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WRITE_SUCCESS", __func__);
#endif
            i2c_master_send_success_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_SYS_TICK_1ms:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_SYS_TICK_1ms", __func__);
#endif
            i2c_1ms_callback(self, e_pst);
            break;
    }

    if (i2c_master_fault_cnt(self, e_pst, I2C_MASTER_FAUL_CNT))
    {
        i2c_master_stop(self, e_pst);
        chsm_recall(self, e_pst);
        clear_transaction_info(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_read(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_DEFER_QUEUE_OVERFLOW:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_DEFER_QUEUE_OVERFLOW", __func__);
#endif
            i2c_master_clear_defer_queue(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_QUEUE_OVERFLOW:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_QUEUE_OVERFLOW", __func__);
#endif
            i2c_master_clear_queue(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_R_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_R_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_READ_FAIL:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_READ_FAIL", __func__);
#endif
            i2c_master_send_fail_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_READ_SUCCESS:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_READ_SUCCESS", __func__);
#endif
            i2c_master_send_success_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_W_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_W_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_WR_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WR_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_WRITE_FAIL:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WRITE_FAIL", __func__);
#endif
            i2c_master_send_fail_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_SYS_TICK_1ms:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_SYS_TICK_1ms", __func__);
#endif
            i2c_1ms_callback(self, e_pst);
            break;
    }

    if (i2c_master_fault_cnt(self, e_pst, I2C_MASTER_FAUL_CNT))
    {
        i2c_master_stop(self, e_pst);
        chsm_recall(self, e_pst);
        clear_transaction_info(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_wr_write(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_DEFER_QUEUE_OVERFLOW:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_DEFER_QUEUE_OVERFLOW", __func__);
#endif
            i2c_master_clear_defer_queue(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_QUEUE_OVERFLOW:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_QUEUE_OVERFLOW", __func__);
#endif
            i2c_master_clear_queue(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_R_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_R_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_READ_FAIL:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_READ_FAIL", __func__);
#endif
            i2c_master_send_fail_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_W_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_W_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_WR_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WR_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_WRITE_FAIL:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WRITE_FAIL", __func__);
#endif
            i2c_master_send_fail_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_WRITE_SUCCESS:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WRITE_SUCCESS", __func__);
#endif
            i2c_master_start_rx(self, e_pst);
            return chsm_transition(self, s_wr_read);

        case SIG_SYS_TICK_1ms:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_SYS_TICK_1ms", __func__);
#endif
            i2c_1ms_callback(self, e_pst);
            break;
    }

    if (i2c_master_fault_cnt(self, e_pst, I2C_MASTER_FAUL_CNT))
    {
        i2c_master_stop(self, e_pst);
        chsm_recall(self, e_pst);
        clear_transaction_info(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_wr_read(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_DEFER_QUEUE_OVERFLOW:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_DEFER_QUEUE_OVERFLOW", __func__);
#endif
            i2c_master_clear_defer_queue(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_QUEUE_OVERFLOW:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_QUEUE_OVERFLOW", __func__);
#endif
            i2c_master_clear_queue(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_R_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_R_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_READ_FAIL:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_READ_FAIL", __func__);
#endif
            i2c_master_send_fail_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_READ_SUCCESS:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_READ_SUCCESS", __func__);
#endif
            i2c_master_send_success_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_W_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_W_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_WR_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WR_TRANSACTION", __func__);
#endif
            chsm_defer(self, e_pst);
            break;

        case SIG_I2C_WRITE_FAIL:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WRITE_FAIL", __func__);
#endif
            i2c_master_send_fail_response(self, e_pst);
            i2c_master_stop(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_SYS_TICK_1ms:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_SYS_TICK_1ms", __func__);
#endif
            i2c_1ms_callback(self, e_pst);
            break;
    }

    if (i2c_master_fault_cnt(self, e_pst, I2C_MASTER_FAUL_CNT))
    {
        i2c_master_stop(self, e_pst);
        chsm_recall(self, e_pst);
        clear_transaction_info(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_scan_idle(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_ADDRS_RELEASE:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_ADDRS_RELEASE", __func__);
#endif
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_I2C_W_TRANSACTION:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_W_TRANSACTION", __func__);
#endif
            store_transaction_info(self, e_pst);
            i2c_scan_start_step(self, e_pst);
            return chsm_transition(self, s_scan_write);

        case SIG_SYS_TICK_1ms:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_SYS_TICK_1ms", __func__);
#endif
            i2c_1ms_callback(self, e_pst);
            break;
    }

    if (i2c_master_device_addr_max_cnt(self, e_pst))
    {
        chsm_recall(self, e_pst);
        return chsm_transition(self, s_scan_idle);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_scan_write(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_WRITE_FAIL:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WRITE_FAIL", __func__);
#endif
            i2c_master_inc_dev_addr(self, e_pst);
            chsm_recall(self, e_pst);
            return chsm_transition(self, s_scan_idle);

        case SIG_I2C_WRITE_SUCCESS:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_I2C_WRITE_SUCCESS", __func__);
#endif
            i2c_master_inc_success_dev_addr(self, e_pst);
            chsm_recall(self, e_pst);
            return chsm_transition(self, s_scan_idle);

        case SIG_SYS_TICK_1ms:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_SYS_TICK_1ms", __func__);
#endif
            i2c_1ms_callback(self, e_pst);
            break;
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_i2c_master_reset_slave_comm(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_SYS_TICK_1ms:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_SYS_TICK_1ms", __func__);
#endif
            i2c_1ms_callback(self, e_pst);
            break;
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_reset_periph(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_SYS_TICK_1ms:
#ifndef CHSM_CFG_NO_DEBUG
            i2c_master_debug_log_func(self, e_pst, "SIG_SYS_TICK_1ms", __func__);
#endif
            i2c_1ms_callback(self, e_pst);
            break;
    }

    return chsm_ignored(self);
}


chsm_result_ten i2c_master_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            i2c_master_init(self, e_pst);
            chsm_recall(self, e_pst);
            clear_transaction_info(self, e_pst);
            return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}
