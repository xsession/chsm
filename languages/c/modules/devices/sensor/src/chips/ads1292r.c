/* Texas Instruments ADS1292R, 2-channel 24-bit ECG/respiration front end on SPI mode 1, from the data sheet SBAS502C (table 15
   commands, table 16 registers, 8.3.8 data format, 8.5.1.5 data retrieval, table 13 settling). The part starts in RDATAC
   mode, so the check sends SDATAC (11h) first and reads the ID register (RREG 20h 00h): 73h for the ADS1292R.
   Configuration: CONFIG1 02h (continuous, 500 SPS), CONFIG2 A0h (reference buffer on, 2.42 V), CH1SET and CH2SET 10h (gain 1,
   electrode inputs). A measurement: START (08h), wait for the first result (tSETTLE = 1028 tMOD = 8.0 ms at 500 SPS), RDATA
   (12h) and the 9 bytes: status (1100 in the top bits), channel 1, channel 2, then STOP (0Ah). 1 LSB = VREF / (2^23 - 1) at
   gain 1. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define ADS1292R_VREF_V         2.42f

static bool ads1292r_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if ((d[0] & 0xF0) != 0xC0) return false;                                  /* the status word starts with 1100 */
    for (uint8_t i = 0; i < 2; i++)
    {
        const uint8_t *p = d + 3 + 3 * i;
        int32_t code = (int32_t)((uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]);
        if (code & 0x800000) code -= 0x1000000;
        v[i] = (float)code * (ADS1292R_VREF_V / 8388607.0f);
    }
    return true;
}

const sensor_chip_tst sensor_ads1292r_st = {
    .name_pc = "ADS1292R", .address_u8 = 0x00, .spi_mode_u8 = 1, .power_up_ms_u16 = 2,     /* tPOR: 212 tMOD = 1.7 ms */
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x11), SENSOR_ID(0x73, 0x20, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x41, 0x01, 0x02, 0xA0), SENSOR_WRITE(0x44, 0x01, 0x10, 0x10)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x08), SENSOR_READ(9, 0x12), SENSOR_WRITE(0x0A)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x04)),
    },
    .data_size_u16 = 9,
    SENSOR_CHANNELS({"channel1", "V"}, {"channel2", "V"}),
    .decode = ads1292r_decode,
};
