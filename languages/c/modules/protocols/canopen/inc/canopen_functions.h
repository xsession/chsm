#ifndef CANOPEN_FUNCTIONS_H
#define CANOPEN_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "canopen.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void co_node_frame (chsm_tst *self, const cevent_tst *e_pst);

void co_node_init (chsm_tst *self, const cevent_tst *e_pst);

void co_node_tick (chsm_tst *self, const cevent_tst *e_pst);

void co_request_reset (chsm_tst *self, const cevent_tst *e_pst);

void co_reset_communication (chsm_tst *self, const cevent_tst *e_pst);


bool co_without_node_id (chsm_tst *self, const cevent_tst *e_pst);


typedef enum canopen_state_id_ten
{
    S_UNCONFIGURED = 0,
    S_PREOPERATIONAL = 2,
    S_OPERATIONAL = 3,
    S_STOPPED = 4,
} canopen_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:

    co_enter


The following guards shall be declared and implemented by the user:

    co_commanded

*/

#endif
