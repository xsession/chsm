#ifndef DAC8565_H
#define DAC8565_H

#include "spi_master.h"
#include "crf.h"
#include "signal_classes_modules.h"

/*
DAC8565
=======

Driver of the TI DAC8565, four 16-bit voltage outputs on SPI (SBAS411C). Post SIG_DAC8565_OUTPUTS with the four codes
(0 is 0 V, 65535 is VREF - 1 LSB); the module sends them as four 24-bit frames through the SPI master: the first
three only fill the buffers of A, B and C, the last fills D and loads all four DACs at once. When the frames are out,
the module sends SIG_DAC8565_SUCCESS (or SIG_DAC8565_FAIL) with its send function. New outputs that come while a
write is under way are sent after it; only the newest wait.

The SPI master has to use mode 1 (data are taken on the falling SCLK edge) and keep SYNC low for each 3-byte frame.
*/


typedef enum dac8565_signals_ten
{
    SIG_DAC8565_OUTPUTS = SIGNAL_FROM_CLASS(SIG_CLASS_DAC8565),

    /* Result signals */
    SIG_DAC8565_SUCCESS,
    SIG_DAC8565_FAIL,
} dac8565_signals_ten;

#define SIG_DAC8565_OUTPUTS_TYPE    dac8565_outputs_tst

#define SIG_DAC8565_SUCCESS_TYPE    cevent_tst
#define SIG_DAC8565_FAIL_TYPE       cevent_tst

/*
 * EVENT DEFINITIONS
 */

typedef struct dac8565_outputs_tst
{
    cevent_tst          super;          // Signal and GC stuff
    uint16_t            outputs[4];
} dac8565_outputs_tst;

/*
 * ACTIVE OBJECT
 */

typedef struct dac8565_tst dac8565_tst;

typedef struct dac8565_cfg_tst
{
    uint8_t             slave_idx_u8;   // chip select of the SPI master
} dac8565_cfg_tst;

struct dac8565_tst
{
    chsm_tst            super;
    dac8565_cfg_tst     config_st;

    spi_transaction_tst t_st;
    uint8_t             tx_au8[3];
    uint8_t             rx_au8[3];
    uint16_t            sending_au16[4];    // the outputs being written
    uint16_t            waiting_au16[4];    // the next ones
    bool                waiting_b;
    uint8_t             channel_u8;         // the channel of the frame on its way
};

/* the control byte (DB23..DB16) */
#define DAC8565_STORE           0x00u       // LD1 LD0 = 00: only the buffer of the channel
#define DAC8565_STORE_LOAD      0x10u       // 01: the buffer and the DAC of the channel
#define DAC8565_STORE_LOAD_ALL  0x20u       // 10: the buffer of the channel, then all DACs from their buffers
#define DAC8565_CHANNEL(N)      ((uint8_t)((N) << 1))  // DB18, DB17
#define DAC8565_POWER_DOWN      0x01u       // PD0; PD1 and PD2 are the two first data bits

chsm_result_ten dac8565_top(chsm_tst *self, const cevent_tst  *e_pst);


#endif
