#ifndef CO_LSS_MASTER_FUNCTIONS_H
#define CO_LSS_MASTER_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_lss.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void lssm_ask (chsm_tst *self, const cevent_tst *e_pst);

void lssm_done (chsm_tst *self, const cevent_tst *e_pst);

void lssm_frame (chsm_tst *self, const cevent_tst *e_pst);

void lssm_scan_begin (chsm_tst *self, const cevent_tst *e_pst);

void lssm_scan_tick (chsm_tst *self, const cevent_tst *e_pst);

void lssm_tick (chsm_tst *self, const cevent_tst *e_pst);


bool lssm_answered (chsm_tst *self, const cevent_tst *e_pst);

bool lssm_asked (chsm_tst *self, const cevent_tst *e_pst);

bool lssm_scan_asked (chsm_tst *self, const cevent_tst *e_pst);

bool lssm_scan_ended (chsm_tst *self, const cevent_tst *e_pst);

bool lssm_time_over (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_lss_master_state_id_ten
{
    S_IDLE = 0,
    S_ASKING = 1,
    S_SCANNING = 2,
} co_lss_master_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:


The following guards shall be declared and implemented by the user:

*/

#endif
