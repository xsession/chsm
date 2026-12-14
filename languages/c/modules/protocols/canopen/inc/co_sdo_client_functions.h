#ifndef CO_SDO_CLIENT_FUNCTIONS_H
#define CO_SDO_CLIENT_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "co_sdo_client.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void client_burst (chsm_tst *self, const cevent_tst *e_pst);

void client_dl_begun (chsm_tst *self, const cevent_tst *e_pst);

void client_dl_block_ack (chsm_tst *self, const cevent_tst *e_pst);

void client_dl_block_begun (chsm_tst *self, const cevent_tst *e_pst);

void client_dl_block_ended (chsm_tst *self, const cevent_tst *e_pst);

void client_dl_segment (chsm_tst *self, const cevent_tst *e_pst);

void client_reset (chsm_tst *self, const cevent_tst *e_pst);

void client_rest (chsm_tst *self, const cevent_tst *e_pst);

void client_tick (chsm_tst *self, const cevent_tst *e_pst);

void client_ul_begun (chsm_tst *self, const cevent_tst *e_pst);

void client_ul_block_begun (chsm_tst *self, const cevent_tst *e_pst);

void client_ul_block_ended (chsm_tst *self, const cevent_tst *e_pst);

void client_ul_block_segment (chsm_tst *self, const cevent_tst *e_pst);

void client_ul_segment (chsm_tst *self, const cevent_tst *e_pst);


bool client_may_not_talk (chsm_tst *self, const cevent_tst *e_pst);

bool client_timeout (chsm_tst *self, const cevent_tst *e_pst);


typedef enum co_sdo_client_state_id_ten
{
    S_IDLE = 0,
    S_DOWNLOAD = 2,
    S_DOWNLOAD_SEGMENTS = 3,
    S_BLOCK_DOWNLOAD = 4,
    S_BLOCK_SENDING = 5,
    S_BLOCK_DOWNLOAD_END = 6,
    S_UPLOAD = 7,
    S_UPLOAD_SEGMENTS = 8,
    S_BLOCK_UPLOAD = 9,
    S_BLOCK_RECEIVING = 10,
    S_BLOCK_UPLOAD_END = 11,
} co_sdo_client_state_id_ten;

/*
Signals:
    SIG_CAN_FRAME 
    SIG_I_CANOPEN_RESET 
    SIG_SYS_TICK_1ms 

The following functions shall be declared and implemented by the user:

    client_begin

    client_cancel


The following guards shall be declared and implemented by the user:

    client_asked

    client_next

*/

#endif
