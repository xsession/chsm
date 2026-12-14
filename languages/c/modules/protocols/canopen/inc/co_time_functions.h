#ifndef CO_TIME_FUNCTIONS_H
#define CO_TIME_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_time.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void time_frame (chsm_tst *self, const cevent_tst *e_pst);

void time_reset (chsm_tst *self, const cevent_tst *e_pst);

void time_tick (chsm_tst *self, const cevent_tst *e_pst);


bool time_is_set (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_time_state_id_ten
{
    S_UNSET = 0,
    S_SET = 1,
} co_time_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_I_CANOPEN_RESET 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:


The following guards shall be declared and implemented by the user:

*/

#endif
