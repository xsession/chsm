#include "chsm.h"
#include "cevent.h"
#include "sensor_functions.h"
#include "sensor.h"


static chsm_result_ten s_offline(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_identify(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_configure(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_measure(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_asleep(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_waking(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_offline(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_SYS_TICK_1ms:
            sensor_tick(self, e_pst);
            break;
    }

    if (sensor_retry_due(self, e_pst))
    {
        sensor_begin(self, e_pst, SENSOR_IDENTIFY);
        return chsm_transition(self, s_identify);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_identify(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_RESULT_ADDR_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_DATA_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_FAIL:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sensor_tick(self, e_pst);
            break;
    }

    if (sensor_sequence_done(self, e_pst))
    {
        sensor_begin(self, e_pst, SENSOR_CONFIGURE);
        return chsm_transition(self, s_configure);
    }

    if (sensor_broken(self, e_pst))
    {
        sensor_report_offline(self, e_pst);
        sensor_wait_retry(self, e_pst);
        return chsm_transition(self, s_offline);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_configure(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_RESULT_ADDR_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_DATA_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_FAIL:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sensor_tick(self, e_pst);
            break;
    }

    if (sensor_sequence_done(self, e_pst))
    {
        sensor_report_online(self, e_pst);
        sensor_begin(self, e_pst, SENSOR_MEASURE);
        return chsm_transition(self, s_measure);
    }

    if (sensor_broken(self, e_pst))
    {
        sensor_report_offline(self, e_pst);
        sensor_wait_retry(self, e_pst);
        return chsm_transition(self, s_offline);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_measure(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_RESULT_ADDR_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_DATA_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_FAIL:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sensor_tick(self, e_pst);
            break;
    }

    if (sensor_sequence_done(self, e_pst))
    {
        sensor_publish(self, e_pst);
        sensor_rest(self, e_pst);
        return chsm_transition(self, s_idle);
    }

    if (sensor_broken(self, e_pst))
    {
        sensor_report_offline(self, e_pst);
        sensor_wait_retry(self, e_pst);
        return chsm_transition(self, s_offline);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_RESULT_ADDR_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_DATA_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SENSOR_READ:
            sensor_begin(self, e_pst, SENSOR_MEASURE);
            return chsm_transition(self, s_measure);

        case SIG_SENSOR_SLEEP:
            sensor_begin(self, e_pst, SENSOR_SLEEP);
            return chsm_transition(self, s_asleep);

        case SIG_SPI_MASTER_RESULT_FAIL:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sensor_tick(self, e_pst);
            break;
    }

    if (sensor_period_over(self, e_pst))
    {
        sensor_begin(self, e_pst, SENSOR_MEASURE);
        return chsm_transition(self, s_measure);
    }

    if (sensor_broken(self, e_pst))
    {
        sensor_report_offline(self, e_pst);
        sensor_wait_retry(self, e_pst);
        return chsm_transition(self, s_offline);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_asleep(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_RESULT_ADDR_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_DATA_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SENSOR_WAKE:
            sensor_begin(self, e_pst, SENSOR_WAKE);
            return chsm_transition(self, s_waking);

        case SIG_SPI_MASTER_RESULT_FAIL:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sensor_tick(self, e_pst);
            break;
    }

    if (sensor_broken(self, e_pst))
    {
        sensor_report_offline(self, e_pst);
        sensor_wait_retry(self, e_pst);
        return chsm_transition(self, s_offline);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_waking(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_I2C_RESULT_ADDR_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_DATA_NACK:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_I2C_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_FAIL:
            sensor_step_failed(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_SUCCESS:
            sensor_step_done(self, e_pst);
            break;

        case SIG_SYS_TICK_1ms:
            sensor_tick(self, e_pst);
            break;
    }

    if (sensor_sequence_done(self, e_pst))
    {
        sensor_begin(self, e_pst, SENSOR_CONFIGURE);
        return chsm_transition(self, s_configure);
    }

    if (sensor_broken(self, e_pst))
    {
        sensor_report_offline(self, e_pst);
        sensor_wait_retry(self, e_pst);
        return chsm_transition(self, s_offline);
    }

    return chsm_ignored(self);
}


chsm_result_ten sensor_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            sensor_init(self, e_pst);
            sensor_wait_retry(self, e_pst);
            return chsm_transition(self, s_offline);
    }

    return chsm_ignored(self);
}
