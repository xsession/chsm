/* Texas Instruments ADS1220, 24-bit ADC with 4 inputs, internal 2.048 V reference and temperature sensor, on SPI mode 1, from
   the data sheet SBAS501D (8.5.3 commands, 8.6 registers, 8.5.2 data format, 8.3.13 temperature sensor, table 8-4).
   There is no identity register: the check resets the part (RESET 06h, then 50 us + 32 tCLK) and reads back what it wrote
   to register 0. Configuration: registers 1..3 = C0h 00h 00h (1000 SPS normal mode, single-shot, internal reference).
   A measurement writes register 0 (MUX = AINx against AVSS, gain 1, PGA bypassed), which starts one conversion (4242 tCLK =
   1.04 ms), and reads it with RDATA; the temperature sets TS in register 1 and puts it back. Codes: two's complement, 1 LSB =
   2 * 2.048 V / 2^24; temperature 14 bits left-justified, 0.03125 degC. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define ADS1220_INPUT(CH)       SENSOR_WRITE_WAIT(2, 0x40, (0x8 + (CH)) << 4 | 0x01), SENSOR_READ(3, 0x10)

static int32_t ads1220_s24(const uint8_t *d)
{
    int32_t v = (int32_t)((uint32_t)d[0] << 16 | (uint32_t)d[1] << 8 | d[2]);
    return (v & 0x800000) ? v - 0x1000000 : v;
}

static bool ads1220_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 4; i++) v[i] = (float)ads1220_s24(d + 3 * i) * (2.048f / 8388608.0f);
    v[4] = (float)(ads1220_s24(d + 12) / 1024) * 0.03125f;
    return true;
}

const sensor_chip_tst sensor_ads1220_st = {
    .name_pc = "ADS1220", .address_u8 = 0x00, .spi_mode_u8 = 1, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(1, 0x06), SENSOR_WRITE(0x40, 0x81), SENSOR_ID(0x81, 0x20)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x46, 0xC0, 0x00, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(ADS1220_INPUT(0), ADS1220_INPUT(1), ADS1220_INPUT(2), ADS1220_INPUT(3),
                                          SENSOR_WRITE_WAIT(2, 0x44, 0xC2), SENSOR_READ(3, 0x10), SENSOR_WRITE(0x44, 0xC0)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x02)),
    },
    .data_size_u16 = 15,
    SENSOR_CHANNELS({"input0", "V"}, {"input1", "V"}, {"input2", "V"}, {"input3", "V"}, {"temperature", "degC"}),
    .decode = ads1220_decode,
};
