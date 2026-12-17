/* Broadcom (Avago): APDS-9960 and APDS-9999 proximity, light and colour sensors. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * APDS9960: light at 1x and 64 cycles (178 ms), proximity at 4x, 8 pulses of 8 us, 100 mA. Lux from clear with the
 * sheet's 23.6 counts per uW/cm2 at 16x (white LED of 560 nm, 6.796 lx per uW/cm2), taken for 10 cycles. Distance of the
 * sheet's 90 % grey card: PDATA 120 at 100 mm and 10 without it, the light falling with the square of the distance.
 */

static bool apds9960_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    float c = le16(d), r = le16(d + 2), g = le16(d + 4), b = le16(d + 6), p = d[8], sum = r + g + b;
    (void)cal;
    if (c >= 65535.0f) return false;
    v[0] = c * (6.796f * 10.0f * 16.0f) / (23.6f * 64.0f);
    v[1] = sum > 0.0f ? 100.0f * r / sum : 0.0f;
    v[2] = sum > 0.0f ? 100.0f * g / sum : 0.0f;
    v[3] = sum > 0.0f ? 100.0f * b / sum : 0.0f;
    v[4] = p > 10.5f ? 100.0f * sensor_sqrt(110.0f / (p - 10.0f)) : 1000.0f;
    return true;
}

const sensor_chip_tst sensor_apds9960_st = {
    .name_pc = "APDS9960", .address_u8 = 0x39, .power_up_ms_u16 = 6,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xAB, 0x92)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00), SENSOR_WRITE(0x81, 256 - 64), SENSOR_WRITE(0x8E, 0x47),
                                          SENSOR_WRITE(0x8F, 0x08), SENSOR_WRITE(0x90, 0x01), SENSOR_WRITE(0x80, 0x07)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(300, 0x03, 0x03, 0x93), SENSOR_READ(9, 0x94)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x07)),
    },
    .data_size_u16 = 9,
    SENSOR_CHANNELS({"illuminance", "lx"}, {"red", "%"}, {"green", "%"}, {"blue", "%"}, {"distance", "mm"}),
    .decode = apds9960_decode,
};

/*
 * APDS9999: light in RGB mode at 3x, 18 bits, 100 ms: 0.180 lx per green count (sheet's table). Proximity 11 bits every
 * 100 ms, 128 pulses at 25 mA: the sheet's 18 % grey card gives 90 counts at 30 mm with 32 pulses at 10 mA, ten times
 * less; the light falls with the square of the distance.
 */

static bool apds9999_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    float p = le16(d) & 0x7FF, g = le24(d + 5) & 0xFFFFF, b = le24(d + 8) & 0xFFFFF, r = le24(d + 11) & 0xFFFFF, sum = r + g + b;
    (void)cal;
    if (le16(d) & 0x0800) return false;
    v[0] = g * 0.180f;
    v[1] = sum > 0.0f ? 100.0f * r / sum : 0.0f;
    v[2] = sum > 0.0f ? 100.0f * g / sum : 0.0f;
    v[3] = sum > 0.0f ? 100.0f * b / sum : 0.0f;
    v[4] = p > 0.0f ? 30.0f * sensor_sqrt(900.0f / p) : 1000.0f;
    return true;
}

const sensor_chip_tst sensor_apds9999_st = {
    .name_pc = "APDS9999", .address_u8 = 0x52, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xC2, 0x06)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00), SENSOR_WRITE(0x01, 0x33), SENSOR_WRITE(0x02, 128),
                                          SENSOR_WRITE(0x03, 0x1D), SENSOR_WRITE(0x04, 0x22), SENSOR_WRITE(0x05, 0x01),
                                          SENSOR_WRITE_WAIT(120, 0x00, 0x07)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(250, 0x08, 0x08, 0x07), SENSOR_READ(14, 0x08)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(120, 0x00, 0x07)),
    },
    .data_size_u16 = 14,
    SENSOR_CHANNELS({"illuminance", "lx"}, {"red", "%"}, {"green", "%"}, {"blue", "%"}, {"distance", "mm"}),
    .decode = apds9999_decode,
};
