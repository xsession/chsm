#ifndef SENSOR_H
#define SENSOR_H

#include <stdbool.h>
#include <stdint.h>

#include "crf.h"
#include "i2c_master.h"
#include "signal_classes_modules.h"
#include "spi_master.h"
#include "sys_if.h"

/*
Sensor
======

One state machine for every sensor that is read over I2C or SPI. What differs
from chip to chip is data: a sensor_chip_tst says which bytes go over the bus
and turns the answer into physical values. inc/sensor_chips.h lists the chips.

The machine
    * looks for the chip and checks its identity,
    * sets it up, then reads it every period or on SIG_SENSOR_READ,
    * sends SIG_SENSOR_VALUES with the values in the units of the chip's channels,
    * sends SIG_SENSOR_ONLINE and SIG_SENSOR_OFFLINE, and starts from the beginning
      when the chip was away: a chip that was plugged in again is set up again,
    * puts the chip to sleep on SIG_SENSOR_SLEEP and wakes it on SIG_SENSOR_WAKE.

It needs SIG_SYS_TICK_1ms, and a send function that gives SIG_I2C_..._TRANSACTION
to an i2c_master, SIG_SPI_MASTER_TRANSACTION to an spi_master and the
SIG_SENSOR_ events to the application.
*/

typedef enum sensor_signals_ten
{
    SIG_SENSOR_VALUES = SIGNAL_FROM_CLASS(SIG_CLASS_SENSOR),
    SIG_SENSOR_ONLINE,
    SIG_SENSOR_OFFLINE,
    SIG_SENSOR_READ,
    SIG_SENSOR_SLEEP,
    SIG_SENSOR_WAKE,
} sensor_signals_ten;

#define SIG_SENSOR_VALUES_TYPE      sensor_event_tst
#define SIG_SENSOR_ONLINE_TYPE      sensor_event_tst
#define SIG_SENSOR_OFFLINE_TYPE     sensor_event_tst
#define SIG_SENSOR_READ_TYPE        cevent_tst
#define SIG_SENSOR_SLEEP_TYPE       cevent_tst
#define SIG_SENSOR_WAKE_TYPE        cevent_tst

#define SENSOR_MAX_VALUES           16U
#define SENSOR_SCRATCH_SIZE         40U

typedef struct sensor_tst sensor_tst;

/*
 * What a chip is
 */

typedef enum sensor_into_ten
{
    SENSOR_INTO_NOTHING,    // The answer is only checked (at most SENSOR_SCRATCH_SIZE bytes)
    SENSOR_INTO_DATA,       // The answer is added to the data decode() gets
    SENSOR_INTO_CAL,        // The answer is added to the calibration data, which stays
} sensor_into_ten;

/*
 * One transfer: the bytes to write, then the bytes to read without a STOP between
 * them, then a pause. With a mask, (answer[at] & mask) has to be one of the two
 * values; the transfer is repeated for patience_ms until it is. Without patience
 * a wrong answer means that this is another chip.
 */
typedef struct sensor_step_tst
{
    const uint8_t*      tx_pu8;
    uint8_t             tx_len_u8;
    uint16_t            rx_len_u16;
    sensor_into_ten     into_en;
    uint8_t             at_u8;
    uint8_t             mask_u8;
    uint8_t             value_u8;
    uint8_t             or_value_u8;        // 0: there is no second value
    uint16_t            patience_ms_u16;
    uint16_t            pause_ms_u16;
} sensor_step_tst;

typedef struct sensor_sequence_tst
{
    const sensor_step_tst*  step_ast;
    uint8_t                 cnt_u8;
} sensor_sequence_tst;

#define SENSOR_TX(...)              .tx_pu8 = (const uint8_t[]){__VA_ARGS__}, .tx_len_u8 = sizeof((const uint8_t[]){__VA_ARGS__})
#define SENSOR_WRITE(...)           {SENSOR_TX(__VA_ARGS__)}
#define SENSOR_WRITE_WAIT(MS, ...)  {SENSOR_TX(__VA_ARGS__), .pause_ms_u16 = (MS)}
#define SENSOR_READ(LEN, ...)       {SENSOR_TX(__VA_ARGS__), .rx_len_u16 = (LEN), .into_en = SENSOR_INTO_DATA}
#define SENSOR_READ_ONLY(LEN)       {.rx_len_u16 = (LEN), .into_en = SENSOR_INTO_DATA}
#define SENSOR_READ_CAL(LEN, ...)   {SENSOR_TX(__VA_ARGS__), .rx_len_u16 = (LEN), .into_en = SENSOR_INTO_CAL}
#define SENSOR_ID(VALUE, ...)       {SENSOR_TX(__VA_ARGS__), .rx_len_u16 = 1, .mask_u8 = 0xFF, .value_u8 = (VALUE)}
#define SENSOR_ID2(VALUE, OTHER, ...) {SENSOR_TX(__VA_ARGS__), .rx_len_u16 = 1, .mask_u8 = 0xFF, .value_u8 = (VALUE), .or_value_u8 = (OTHER)}
#define SENSOR_POLL(MS, MASK, VALUE, ...) {SENSOR_TX(__VA_ARGS__), .rx_len_u16 = 1, .mask_u8 = (MASK), .value_u8 = (VALUE), .patience_ms_u16 = (MS)}
#define SENSOR_PAUSE(MS)            {.pause_ms_u16 = (MS)}
#define SENSOR_STEPS(...)           {.step_ast = (const sensor_step_tst[]){__VA_ARGS__}, \
                                     .cnt_u8 = sizeof((const sensor_step_tst[]){__VA_ARGS__}) / sizeof(sensor_step_tst)}

typedef enum sensor_job_ten
{
    SENSOR_IDENTIFY,
    SENSOR_CONFIGURE,
    SENSOR_MEASURE,
    SENSOR_SLEEP,
    SENSOR_WAKE,
    SENSOR_JOB_CNT
} sensor_job_ten;

typedef struct sensor_channel_tst
{
    const char*         name_pc;
    const char*         unit_pc;
} sensor_channel_tst;

typedef struct sensor_chip_tst
{
    const char*             name_pc;
    uint8_t                 address_u8;             // Usual I2C address, 0: an SPI chip
    uint8_t                 spi_mode_u8;            // CPOL in bit 1, CPHA in bit 0
    uint16_t                power_up_ms_u16;        // From the supply to the first transfer
    sensor_sequence_tst     job_ast[SENSOR_JOB_CNT];
    uint16_t                cal_size_u16;           // Bytes the steps into SENSOR_INTO_CAL read
    uint16_t                data_size_u16;          // Bytes the steps into SENSOR_INTO_DATA read
    uint8_t                 channel_cnt_u8;
    const sensor_channel_tst* channel_ast;

    /* Data to values. False: the data are not valid (checksum, not ready, out of
       range); the values of the last good measurement stay. */
    bool                    (*decode)(const uint8_t *cal_pu8, const uint8_t *data_pu8, float *value_pf32);
} sensor_chip_tst;

#define SENSOR_CHANNELS(...)        .channel_ast = (const sensor_channel_tst[]){__VA_ARGS__}, \
                                    .channel_cnt_u8 = sizeof((const sensor_channel_tst[]){__VA_ARGS__}) / sizeof(sensor_channel_tst)

/*
 * EVENT DEFINITIONS
 */

typedef struct sensor_event_tst
{
    cevent_tst              super;
    uint16_t                id_u16;             // From the configuration
    const sensor_tst*       sensor_pst;         // The values: sensor_pst->value_af32
} sensor_event_tst;

/*
 * ACTIVE OBJECT
 */

typedef struct sensor_cfg_tst
{
    const sensor_chip_tst*  chip_pst;
    uint8_t                 address_u8;         // 0: the chip's usual one
    uint8_t                 slave_idx_u8;       // SPI: the chip select, as the SPI driver counts them
    uint16_t                id_u16;             // Goes into the events
    uint32_t                period_ms_u32;      // 0: only on SIG_SENSOR_READ
    uint8_t*                buffer_pu8;         // At least chip_pst->cal_size_u16 + chip_pst->data_size_u16 bytes
    uint16_t                buffer_size_u16;
} sensor_cfg_tst;

struct sensor_tst
{
    chsm_tst                super;
    sensor_cfg_tst          config_st;

    float                   value_af32[SENSOR_MAX_VALUES];
    bool                    valid_b;            // value_af32 comes from this chip and is not older than a period
    bool                    online_b;
    uint32_t                measured_cnt_u32;
    uint32_t                invalid_cnt_u32;    // Measurements decode() did not accept

    uint32_t                since_ms_u32;       // Since the last measurement began
    uint32_t                timer_ms_u32;
    uint32_t                waited_ms_u32;
    uint32_t                retry_ms_u32;
    const sensor_sequence_tst* sequence_pst;
    uint16_t                data_cnt_u16;
    uint16_t                cal_cnt_u16;
    uint8_t                 step_u8;
    uint8_t                 error_cnt_u8;
    bool                    busy_b;
    bool                    pausing_b;
    bool                    wrong_chip_b;
    uint8_t                 scratch_au8[SENSOR_SCRATCH_SIZE];
    uint8_t                 tx_au8[SENSOR_SCRATCH_SIZE];
    i2c_transaction_tst     i2c_st;
    spi_transaction_tst     spi_st;
};

chsm_result_ten sensor_top(chsm_tst *self, const cevent_tst *e_pst);

void sensor_begin(chsm_tst *self, const cevent_tst *e_pst, sensor_job_ten job_en);

#define SENSOR_RETRY_MS             1000U   // From a chip that does not answer to the next try
#define SENSOR_REPEAT_MS            2U      // Between the polls of a status
#define SENSOR_MAX_ERRORS           5U      // Failed transfers in a row
#define SENSOR_ANSWER_MS            500U    // For the bus driver to finish a transfer

#endif
