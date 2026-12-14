#ifndef CO_LSS_SLAVE_FUNCTIONS_H
#define CO_LSS_SLAVE_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_lss.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void lss_configuration_frame (chsm_tst *self, const cevent_tst *e_pst);

void lss_tick (chsm_tst *self, const cevent_tst *e_pst);

void lss_use_node_id (chsm_tst *self, const cevent_tst *e_pst);

void lss_waiting_frame (chsm_tst *self, const cevent_tst *e_pst);


bool lss_bitrate_wanted (chsm_tst *self, const cevent_tst *e_pst);

bool lss_delay_over (chsm_tst *self, const cevent_tst *e_pst);

bool lss_to_configuration (chsm_tst *self, const cevent_tst *e_pst);

bool lss_to_waiting (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_lss_slave_state_id_ten
{
    S_WAITING = 0,
    S_CONFIGURATION = 1,
    S_SILENT = 2,
    S_NEW_RATE = 3,
} co_lss_slave_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:

    lss_tell_bitrate


The following guards shall be declared and implemented by the user:

*/

#endif
