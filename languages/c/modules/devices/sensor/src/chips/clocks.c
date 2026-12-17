/* Real-time clocks. Channels: the time and date as numbers, the chip's temperature. */
#include "sensor_chips.h"
#include "sensor_math.h"

static uint8_t bcd(uint8_t value)
{
    return (uint8_t)((value >> 4) * 10U + (value & 0x0FU));
}

/* Hours in 24- or 12-hour form: bit 5 PM, bits 4 to 0 the hour 1 to 12. */
static float hours(uint8_t value, bool twelve)
{
    if (!twelve) return bcd(value & 0x3F);
    return (float)(bcd(value & 0x1F) % 12U + ((value & 0x20) ? 12U : 0U));
}

/*
 * DS3231, DS3232M: one read of 00 to 12. The driver takes the control register: it asks for a temperature reading
 * each time (bit 5), which also leaves the alarms' interrupts off and INT/SQW as their pin. "set" is 0 when the
 * oscillator stopped since the time was last set (the flag of 0F bit 7).
 */

static bool ds3231_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = bcd(d[0] & 0x7F);
    v[1] = bcd(d[1] & 0x7F);
    v[2] = hours(d[2], (d[2] & 0x40) != 0);
    v[3] = bcd(d[4] & 0x3F);
    v[4] = bcd(d[5] & 0x1F);
    v[5] = 2000.0f + bcd(d[6]) + ((d[5] & 0x80) ? 100.0f : 0.0f);
    v[6] = (int8_t)d[17] + (d[18] >> 6) * 0.25f;
    v[7] = (d[15] & 0x80) ? 0.0f : 1.0f;
    return true;
}

#define DS3231_JOBS { \
    [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x0F), .rx_len_u16 = 1, .mask_u8 = 0x70, .value_u8 = 0x00}), \
    [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x0E, 0x3C), SENSOR_POLL(300, 0x20, 0x00, 0x0E), SENSOR_READ(19, 0x00)), \
}

#define CLOCK_CHANNELS SENSOR_CHANNELS({"seconds", "s"}, {"minutes", "min"}, {"hours", "h"}, {"day", ""}, {"month", ""}, \
                                       {"year", ""}, {"temperature", "degC"}

const sensor_chip_tst sensor_ds3231_st = {
    .name_pc = "DS3231", .address_u8 = 0x68, .power_up_ms_u16 = 250, .job_ast = DS3231_JOBS, .data_size_u16 = 19,
    CLOCK_CHANNELS, {"set", ""}), .decode = ds3231_decode,
};

/* The DS3232M has bits 6 to 4 of 0F in use: its identity is not checked beyond the address. */
const sensor_chip_tst sensor_ds3232m_st = {
    .name_pc = "DS3232M", .address_u8 = 0x68, .power_up_ms_u16 = 250,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_READ_ONLY(1)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x0E, 0x3C), SENSOR_POLL(300, 0x20, 0x00, 0x0E), SENSOR_READ(19, 0x00)),
    },
    .data_size_u16 = 20,
    CLOCK_CHANNELS, {"set", ""}), .decode = ds3231_decode,
};

/*
 * CBC921 (CBC92141): no identity; the access register keeps only its bits 7, 1 and 0, which is checked. The driver sets
 * bit 0 there (writing the time allowed). A measurement starts a temperature reading, then copies the counters to the
 * registers 00 to 07 and reads them with 1C to 1F. The 10 bits of temperature are taken as kelvin (not confirmed).
 */

static bool cbc921_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = bcd(d[1] & 0x7F) + bcd(d[0]) / 100.0f;
    v[1] = bcd(d[2] & 0x7F);
    v[2] = hours(d[3], (d[8] & 0x40) != 0);
    v[3] = bcd(d[4] & 0x3F);
    v[4] = bcd(d[5] & 0x1F);
    v[5] = ((d[8] & 0x20) ? 2000.0f : 2100.0f) + bcd(d[6]);
    v[6] = (float)((uint16_t)d[10] << 2 | d[11] >> 6) - 273.15f;
    return true;
}

const sensor_chip_tst sensor_cbc921_st = {
    .name_pc = "CBC921", .address_u8 = 0x55, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x10, 0x01), {SENSOR_TX(0x10), .rx_len_u16 = 1, .mask_u8 = 0xFF, .value_u8 = 0x01},
                                          {SENSOR_TX(0x1D), .rx_len_u16 = 1, .mask_u8 = 0x01, .value_u8 = 0x01}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x22, 0x00), SENSOR_WRITE(0x22, 0x80), SENSOR_POLL(50, 0x80, 0x80, 0x23),
                                          SENSOR_WRITE(0x22, 0x01), SENSOR_POLL(20, 0x01, 0x01, 0x23), SENSOR_READ(8, 0x00), SENSOR_READ(4, 0x1C)),
    },
    .data_size_u16 = 12,
    CLOCK_CHANNELS), .decode = cbc921_decode,
};
