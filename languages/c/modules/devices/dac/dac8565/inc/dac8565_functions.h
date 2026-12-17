#ifndef DAC8565_FUNCTIONS_H
#define DAC8565_FUNCTIONS_H

#include "chsm.h"
#include "cevent.h"
#include "dac8565.h"
#include "stdbool.h"

/* The following functions shall be implemented by the user */

void dac8565_done (chsm_tst *self, const cevent_tst *e_pst);

void dac8565_failed (chsm_tst *self, const cevent_tst *e_pst);

void dac8565_init (chsm_tst *self, const cevent_tst *e_pst);

void dac8565_send_next (chsm_tst *self, const cevent_tst *e_pst);

void dac8565_take (chsm_tst *self, const cevent_tst *e_pst);


bool dac8565_more (chsm_tst *self, const cevent_tst *e_pst);

bool dac8565_waiting (chsm_tst *self, const cevent_tst *e_pst);


typedef enum dac8565_state_id_ten
{
    S_IDLE = 1,
    S_SENDING = 2,
} dac8565_state_id_ten;

/*
Signals:
    SIG_DAC8565_OUTPUTS 
    SIG_SPI_MASTER_RESULT_FAIL 
    SIG_SPI_MASTER_RESULT_SUCCESS 

The following functions shall be declared and implemented by the user:


The following guards shall be declared and implemented by the user:

*/

#endif
