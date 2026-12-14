#ifndef CO_RPDO_FUNCTIONS_H
#define CO_RPDO_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_pdo.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void rpdo_begin (chsm_tst *self, const cevent_tst *e_pst);

void rpdo_frame (chsm_tst *self, const cevent_tst *e_pst);

void rpdo_report_back (chsm_tst *self, const cevent_tst *e_pst);

void rpdo_report_late (chsm_tst *self, const cevent_tst *e_pst);

void rpdo_reset (chsm_tst *self, const cevent_tst *e_pst);

void rpdo_sync (chsm_tst *self, const cevent_tst *e_pst);

void rpdo_tick (chsm_tst *self, const cevent_tst *e_pst);

void rpdo_watch (chsm_tst *self, const cevent_tst *e_pst);


bool rpdo_came (chsm_tst *self, const cevent_tst *e_pst);

bool rpdo_deadline_over (chsm_tst *self, const cevent_tst *e_pst);

bool rpdo_disabled (chsm_tst *self, const cevent_tst *e_pst);

bool rpdo_enabled (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_rpdo_state_id_ten
{
    S_OFF = 0,
    S_WAITING = 2,
    S_WATCHED = 3,
    S_LATE = 4,
} co_rpdo_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_I_CANOPEN_RESET 
    SIG_I_CANOPEN_SYNC 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:


The following guards shall be declared and implemented by the user:

*/

#endif
