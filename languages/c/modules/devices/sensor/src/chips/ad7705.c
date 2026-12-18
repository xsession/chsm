/* Analog Devices AD7705, 16-bit sigma-delta ADC with two differential inputs on SPI (mode 3, as the data sheet's 68HC11 and
   8XC51 examples), from the AD7705/AD7706 data sheet rev. A. The identity check resets the part (32 ones) and reads the clock
   register's power-on value 05h. Configuration: clock register 0Ch (CLKDIV = 1 for a 4.9152 MHz crystal, CLK = 1, FS = 00:
   50 Hz), then a self-calibration of each channel (setup 40h: gain 1, bipolar; DRDY after 9 output periods + tP = 181 ms).
   A measurement of a channel: the old word is read (DRDY high), the filter is restarted with FSYNC (setup 01h, then 00h:
   a new word after 3 periods = 60 ms, polled in the DRDY bit of the communications register) and the data register is read.
   Bipolar coding: offset binary, 8000h at 0 V, full scale +-VREF / GAIN. AD7705_VREF_V is the board's reference. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define AD7705_VREF_V           2.5f

#define AD7705_CHANNEL(CH)      {SENSOR_TX(0x38 | (CH)), .rx_len_u16 = 2},          /* the old word: DRDY goes high */ \
                                SENSOR_WRITE(0x10 | (CH), 0x01),                    /* normal, FSYNC = 1 */             \
                                SENSOR_WRITE(0x10 | (CH), 0x00),                    /* FSYNC = 0: 3 periods */        \
                                SENSOR_POLL(100, 0x80, 0x00, 0x08 | (CH)),          /* 0/DRDY of the comm register */ \
                                SENSOR_READ(2, 0x38 | (CH))

static bool ad7705_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 2; i++)
    {
        uint16_t code = (uint16_t)(d[2 * i] << 8 | d[2 * i + 1]);
        v[i] = ((float)code / 32768.0f - 1.0f) * AD7705_VREF_V;
    }
    return true;
}

const sensor_chip_tst sensor_ad7705_st = {
    .name_pc = "AD7705", .address_u8 = 0x00, .spi_mode_u8 = 3, .power_up_ms_u16 = 20,      /* crystal start-up: 16 ms */
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0xFF, 0xFF, 0xFF, 0xFF), SENSOR_ID(0x05, 0x28)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x0C), SENSOR_WRITE_WAIT(200, 0x10, 0x40), SENSOR_WRITE_WAIT(200, 0x11, 0x40)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(AD7705_CHANNEL(0), AD7705_CHANNEL(1)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x04)),                          /* STBY = 1 */
    },
    .data_size_u16 = 4,
    SENSOR_CHANNELS({"input1", "V"}, {"input2", "V"}),
    .decode = ad7705_decode,
};
