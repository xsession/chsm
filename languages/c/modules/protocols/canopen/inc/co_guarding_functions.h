#ifndef CO_GUARDING_FUNCTIONS_H
#define CO_GUARDING_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "canopen.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void co_guarding_begins (chsm_tst *self, const cevent_tst *e_pst);

void co_guarding_frame (chsm_tst *self, const cevent_tst *e_pst);

void co_guarding_lost (chsm_tst *self, const cevent_tst *e_pst);

void co_guarding_reset (chsm_tst *self, const cevent_tst *e_pst);

void co_guarding_tick (chsm_tst *self, const cevent_tst *e_pst);


bool co_guarding_asked (chsm_tst *self, const cevent_tst *e_pst);

bool co_guarding_silent (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_guarding_state_id_ten
{
    S_NG_INACTIVE = 1,
    S_NG_ACTIVE = 2,
} co_guarding_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_I_CANOPEN_RESET 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:


The following guards shall be declared and implemented by the user:

*/

#endif
