#ifndef SENSOR_FUNCTIONS_H
#define SENSOR_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "sensor.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void sensor_init (chsm_tst *self, const cevent_tst *e_pst);

void sensor_publish (chsm_tst *self, const cevent_tst *e_pst);

void sensor_report_offline (chsm_tst *self, const cevent_tst *e_pst);

void sensor_report_online (chsm_tst *self, const cevent_tst *e_pst);

void sensor_rest (chsm_tst *self, const cevent_tst *e_pst);

void sensor_step_done (chsm_tst *self, const cevent_tst *e_pst);

void sensor_step_failed (chsm_tst *self, const cevent_tst *e_pst);

void sensor_tick (chsm_tst *self, const cevent_tst *e_pst);

void sensor_wait_retry (chsm_tst *self, const cevent_tst *e_pst);


bool sensor_broken (chsm_tst *self, const cevent_tst *e_pst);

bool sensor_period_over (chsm_tst *self, const cevent_tst *e_pst);

bool sensor_retry_due (chsm_tst *self, const cevent_tst *e_pst);

bool sensor_sequence_done (chsm_tst *self, const cevent_tst *e_pst);


typedef enum sensor_state_id_ten
{
    S_OFFLINE = 0,
    S_IDENTIFY = 2,
    S_CONFIGURE = 3,
    S_MEASURE = 4,
    S_IDLE = 5,
    S_ASLEEP = 6,
    S_WAKING = 7,
} sensor_state_id_ten;

/*
Signals:
    SIG_I2C_RESULT_ADDR_NACK 
    SIG_I2C_RESULT_DATA_NACK 
    SIG_I2C_RESULT_SUCCESS 
    SIG_SENSOR_READ 
    SIG_SENSOR_SLEEP 
    SIG_SENSOR_WAKE 
    SIG_SPI_MASTER_RESULT_FAIL 
    SIG_SPI_MASTER_RESULT_SUCCESS 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:

    sensor_begin


The following guards shall be declared and implemented by the user:

*/

#endif
