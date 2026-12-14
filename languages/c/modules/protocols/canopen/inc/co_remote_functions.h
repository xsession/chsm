#ifndef CO_REMOTE_FUNCTIONS_H
#define CO_REMOTE_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_master.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void remote_begin_configuration (chsm_tst *self, const cevent_tst *e_pst);

void remote_begin_identity (chsm_tst *self, const cevent_tst *e_pst);

void remote_configure (chsm_tst *self, const cevent_tst *e_pst);

void remote_frame (chsm_tst *self, const cevent_tst *e_pst);

void remote_identify (chsm_tst *self, const cevent_tst *e_pst);

void remote_report_lost (chsm_tst *self, const cevent_tst *e_pst);

void remote_report_running (chsm_tst *self, const cevent_tst *e_pst);

void remote_rest (chsm_tst *self, const cevent_tst *e_pst);

void remote_run (chsm_tst *self, const cevent_tst *e_pst);

void remote_tick (chsm_tst *self, const cevent_tst *e_pst);

void remote_watch (chsm_tst *self, const cevent_tst *e_pst);


bool remote_done (chsm_tst *self, const cevent_tst *e_pst);

bool remote_failed (chsm_tst *self, const cevent_tst *e_pst);

bool remote_no_answer (chsm_tst *self, const cevent_tst *e_pst);

bool remote_restarted (chsm_tst *self, const cevent_tst *e_pst);

bool remote_retry_due (chsm_tst *self, const cevent_tst *e_pst);

bool remote_silent (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_remote_state_id_ten
{
    S_ABSENT = 0,
    S_IDENTIFYING = 2,
    S_CONFIGURING = 3,
    S_RUNNING = 4,
} co_remote_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:

    remote_tell


The following guards shall be declared and implemented by the user:

*/

#endif
