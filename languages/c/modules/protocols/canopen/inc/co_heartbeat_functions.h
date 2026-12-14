#ifndef CO_HEARTBEAT_FUNCTIONS_H
#define CO_HEARTBEAT_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_heartbeat.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void heartbeat_begin (chsm_tst *self, const cevent_tst *e_pst);

void heartbeat_frame (chsm_tst *self, const cevent_tst *e_pst);

void heartbeat_report_back (chsm_tst *self, const cevent_tst *e_pst);

void heartbeat_report_lost (chsm_tst *self, const cevent_tst *e_pst);

void heartbeat_reset (chsm_tst *self, const cevent_tst *e_pst);

void heartbeat_tick (chsm_tst *self, const cevent_tst *e_pst);


bool heartbeat_came (chsm_tst *self, const cevent_tst *e_pst);

bool heartbeat_restarted (chsm_tst *self, const cevent_tst *e_pst);

bool heartbeat_silent (chsm_tst *self, const cevent_tst *e_pst);

bool heartbeat_unwanted (chsm_tst *self, const cevent_tst *e_pst);

bool heartbeat_wanted (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_heartbeat_state_id_ten
{
    S_OFF = 0,
    S_UNKNOWN = 2,
    S_ALIVE = 3,
    S_LOST = 4,
} co_heartbeat_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_I_CANOPEN_RESET 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:


The following guards shall be declared and implemented by the user:

*/

#endif
