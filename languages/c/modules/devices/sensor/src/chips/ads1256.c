/* Texas Instruments ADS1256, 24-bit ADC with 8 inputs on SPI mode 1, from the data sheet SBAS288K (table 24 commands, table 23
   registers, data format, figure 19 input cycling). The ID bits of STATUS are not documented, so the check resets the part
   (RESET FEh, then the self-calibration of < 1 ms at 30 kSPS) and reads DRATE's reset value F0h (RREG 13h 00h).
   Configuration: STATUS 00h, MUX 08h, ADCON 00h (no CLKOUT, PGA 1), DRATE 82h (100 SPS), then SELFCAL (31.2 ms, table 21).
   A measurement per input: MUX = AINx against AINCOM (WREG 51h 00h), SYNC FCh + WAKEUP 00h, DRDY polled in STATUS bit 0
   (t18 = 10.18 ms, table 13), RDATA 01h, 3 bytes. 1 LSB = 2 VREF / (PGA (2^23 - 1)); ADS1256_VREF_V is the board's
   reference. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define ADS1256_VREF_V          2.5f

#define ADS1256_INPUT(CH)       SENSOR_WRITE(0x51, 0x00, (CH) << 4 | 0x08), SENSOR_WRITE(0xFC), SENSOR_WRITE(0x00), \
                                SENSOR_POLL(30, 0x01, 0x00, 0x10, 0x00), SENSOR_READ(3, 0x01)

static bool ads1256_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 8; i++)
    {
        const uint8_t *p = d + 3 * i;
        int32_t code = (int32_t)((uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]);
        if (code & 0x800000) code -= 0x1000000;
        v[i] = (float)code * (2.0f * ADS1256_VREF_V / 8388607.0f);
    }
    return true;
}

const sensor_chip_tst sensor_ads1256_st = {
    .name_pc = "ADS1256", .address_u8 = 0x00, .spi_mode_u8 = 1, .power_up_ms_u16 = 30,       /* crystal start-up: 30 ms */
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0xFE), SENSOR_ID(0xF0, 0x13, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x50, 0x03, 0x00, 0x08, 0x00, 0x82), SENSOR_WRITE_WAIT(40, 0xF0)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(ADS1256_INPUT(0), ADS1256_INPUT(1), ADS1256_INPUT(2), ADS1256_INPUT(3),
                                          ADS1256_INPUT(4), ADS1256_INPUT(5), ADS1256_INPUT(6), ADS1256_INPUT(7)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0xFD)),
    },
    .data_size_u16 = 24,
    SENSOR_CHANNELS({"input0", "V"}, {"input1", "V"}, {"input2", "V"}, {"input3", "V"},
                    {"input4", "V"}, {"input5", "V"}, {"input6", "V"}, {"input7", "V"}),
    .decode = ads1256_decode,
};
