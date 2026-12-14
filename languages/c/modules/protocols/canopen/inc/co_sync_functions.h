#ifndef CO_SYNC_FUNCTIONS_H
#define CO_SYNC_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_sync.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void sync_begin (chsm_tst *self, const cevent_tst *e_pst);

void sync_close_window (chsm_tst *self, const cevent_tst *e_pst);

void sync_frame (chsm_tst *self, const cevent_tst *e_pst);

void sync_open_window (chsm_tst *self, const cevent_tst *e_pst);

void sync_report_back (chsm_tst *self, const cevent_tst *e_pst);

void sync_report_missing (chsm_tst *self, const cevent_tst *e_pst);

void sync_reset (chsm_tst *self, const cevent_tst *e_pst);

void sync_tick (chsm_tst *self, const cevent_tst *e_pst);


bool sync_allowed (chsm_tst *self, const cevent_tst *e_pst);

bool sync_came (chsm_tst *self, const cevent_tst *e_pst);

bool sync_forbidden (chsm_tst *self, const cevent_tst *e_pst);

bool sync_missing (chsm_tst *self, const cevent_tst *e_pst);

bool sync_window_over (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_sync_state_id_ten
{
    S_OFF = 0,
    S_WINDOW_OPEN = 2,
    S_WINDOW_CLOSED = 3,
    S_MISSING = 4,
} co_sync_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_I_CANOPEN_RESET 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:


The following guards shall be declared and implemented by the user:

*/

#endif
