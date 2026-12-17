#include <string.h>
#include "dac8565.h"
#include "dac8565_functions.h"

static const cevent_tst success_st = {.sig = SIG_DAC8565_SUCCESS};
static const cevent_tst fail_st = {.sig = SIG_DAC8565_FAIL};

void dac8565_init(chsm_tst *_self, const cevent_tst *e_pst)
{
    dac8565_tst *self = (dac8565_tst *)_self;

    (void)e_pst;
    self->waiting_b = false;
    self->channel_u8 = 0;
}

/* The newest outputs wait until the machine is free to send them. */
void dac8565_take(chsm_tst *_self, const cevent_tst *e_pst)
{
    dac8565_tst *self = (dac8565_tst *)_self;

    memcpy(self->waiting_au16, ((const dac8565_outputs_tst *)e_pst)->outputs, sizeof self->waiting_au16);
    self->waiting_b = true;
}

bool dac8565_waiting(chsm_tst *_self, const cevent_tst *e_pst)
{
    dac8565_tst *self = (dac8565_tst *)_self;

    (void)e_pst;
    if (!self->waiting_b) return false;
    memcpy(self->sending_au16, self->waiting_au16, sizeof self->sending_au16);
    self->waiting_b = false;
    self->channel_u8 = 0;
    return true;
}

/* One 24-bit frame: A, B and C only into their buffers, D into its buffer and then all four DACs at once. */
void dac8565_send_next(chsm_tst *_self, const cevent_tst *e_pst)
{
    dac8565_tst *self = (dac8565_tst *)_self;
    uint8_t     n_u8 = self->channel_u8;

    (void)e_pst;
    self->tx_au8[0] = (uint8_t)(((3 == n_u8) ? DAC8565_STORE_LOAD_ALL : DAC8565_STORE) | DAC8565_CHANNEL(n_u8));
    self->tx_au8[1] = (uint8_t)(self->sending_au16[n_u8] >> 8);
    self->tx_au8[2] = (uint8_t)(self->sending_au16[n_u8] & 0xFF);
    self->t_st = (spi_transaction_tst){.super.sig = SIG_SPI_MASTER_TRANSACTION, .slave_idx_u8 = self->config_st.slave_idx_u8, .len_u16 = 3,
                                       .target_q_pst = (cqueue_tst *)self, .tx_data_pu8 = self->tx_au8, .rx_data_pu8 = self->rx_au8};
    self->super.send(_self, &self->t_st.super);
}

bool dac8565_more(chsm_tst *_self, const cevent_tst *e_pst)
{
    dac8565_tst *self = (dac8565_tst *)_self;

    (void)e_pst;
    return ++self->channel_u8 < 4;
}

void dac8565_done(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    _self->send(_self, &success_st);
}

void dac8565_failed(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    _self->send(_self, &fail_st);
}
