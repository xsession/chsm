#ifndef CO_TPDO_FUNCTIONS_H
#define CO_TPDO_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_pdo.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void tpdo_begin (chsm_tst *self, const cevent_tst *e_pst);

void tpdo_frame (chsm_tst *self, const cevent_tst *e_pst);

void tpdo_reset (chsm_tst *self, const cevent_tst *e_pst);

void tpdo_send (chsm_tst *self, const cevent_tst *e_pst);

void tpdo_sync (chsm_tst *self, const cevent_tst *e_pst);

void tpdo_tick (chsm_tst *self, const cevent_tst *e_pst);


bool tpdo_disabled (chsm_tst *self, const cevent_tst *e_pst);

bool tpdo_due (chsm_tst *self, const cevent_tst *e_pst);

bool tpdo_enabled (chsm_tst *self, const cevent_tst *e_pst);

bool tpdo_inhibit_over (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_tpdo_state_id_ten
{
    S_OFF = 0,
    S_READY = 2,
    S_INHIBITED = 3,
} co_tpdo_state_id_ten;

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
