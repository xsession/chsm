#ifndef SDO_FUNCTIONS_H
#define SDO_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "canopen.h"
#include "sdo.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void sdo_dl_block_end (chsm_tst *self, const cevent_tst *e_pst);

void sdo_dl_segment (chsm_tst *self, const cevent_tst *e_pst);

void sdo_dl_subblock (chsm_tst *self, const cevent_tst *e_pst);

void sdo_enter (chsm_tst *self, const cevent_tst *e_pst);

void sdo_request (chsm_tst *self, const cevent_tst *e_pst);

void sdo_reset (chsm_tst *self, const cevent_tst *e_pst);

void sdo_tick (chsm_tst *self, const cevent_tst *e_pst);

void sdo_ul_block_ack (chsm_tst *self, const cevent_tst *e_pst);

void sdo_ul_block_end (chsm_tst *self, const cevent_tst *e_pst);

void sdo_ul_block_start (chsm_tst *self, const cevent_tst *e_pst);

void sdo_ul_burst (chsm_tst *self, const cevent_tst *e_pst);

void sdo_ul_segment (chsm_tst *self, const cevent_tst *e_pst);


bool sdo_timeout (chsm_tst *self, const cevent_tst *e_pst);


typedef enum sdo_state_id_ten
{
    S_IDLE = 1,
    S_SEGMENTED_DL = 3,
    S_SEGMENTED_UL = 4,
    S_BLOCK_DL = 5,
    S_BLOCK_DL_END = 6,
    S_BLOCK_UL_START = 7,
    S_BLOCK_UL = 8,
    S_BLOCK_UL_END = 9,
} sdo_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_I_CANOPEN_RESET 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:

    sdo_abort_transfer


The following guards shall be declared and implemented by the user:

    sdo_next

*/

#endif
