#ifndef CO_EMCY_FUNCTIONS_H
#define CO_EMCY_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_emcy.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void emcy_frame (chsm_tst *self, const cevent_tst *e_pst);

void emcy_reset (chsm_tst *self, const cevent_tst *e_pst);

void emcy_send (chsm_tst *self, const cevent_tst *e_pst);

void emcy_tick (chsm_tst *self, const cevent_tst *e_pst);


bool emcy_inhibit_over (chsm_tst *self, const cevent_tst *e_pst);

bool emcy_waiting (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_emcy_state_id_ten
{
    S_READY = 1,
    S_INHIBITED = 2,
} co_emcy_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_I_CANOPEN_RESET 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:


The following guards shall be declared and implemented by the user:

*/

#endif
