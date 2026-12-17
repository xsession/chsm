/* Lite-On: LTR-390UV ambient light and ultraviolet, LTR-303ALS and LTR-329ALS ambient light. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * LTR390: one channel at a time, both at 18 bits and 100 ms; light with gain 1 (the whole range), ultraviolet with gain 18.
 * lux = 0.6 * counts at gain 1; 2300 counts per UV index at gain 18 and 400 ms. A status read before each wait drops an
 * old ready flag.
 */

static bool ltr390_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)(le24(d) & 0xFFFFF) * 0.6f;
    v[1] = (float)(le24(d + 3) & 0xFFFFF) * (4.0f / 2300.0f);
    return true;
}

const sensor_chip_tst sensor_ltr390_st = {
    .name_pc = "LTR390", .address_u8 = 0x53, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x06), .rx_len_u16 = 1, .mask_u8 = 0xF0, .value_u8 = 0xB0}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00), SENSOR_WRITE(0x04, 0x22), SENSOR_WRITE(0x19, 0x10)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(
            SENSOR_WRITE(0x05, 0x00), SENSOR_WRITE(0x00, 0x02), SENSOR_POLL(0, 0x00, 0x00, 0x07),
            SENSOR_POLL(200, 0x08, 0x08, 0x07), SENSOR_READ(3, 0x0D),
            SENSOR_WRITE(0x05, 0x04), SENSOR_WRITE(0x00, 0x0A), SENSOR_POLL(0, 0x00, 0x00, 0x07),
            SENSOR_POLL(200, 0x08, 0x08, 0x07), SENSOR_READ(3, 0x10), SENSOR_WRITE(0x00, 0x00)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"illuminance", "lx"}, {"ultraviolet_index", "UVI"}), .decode = ltr390_decode,
};

/* LTR-303 and LTR-329: gain 1, 100 ms, every 100 ms; the maker's formula by the share of the infrared channel. */

static bool ltr303_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    float ch1 = le16(d), ch0 = le16(d + 2), sum = ch0 + ch1;
    (void)cal;
    if (le16(d) == 65535 || le16(d + 2) == 65535) return false;
    if (ch1 < 0.45f * sum || sum == 0.0f) v[0] = 1.7743f * ch0 + 1.1059f * ch1;
    else if (ch1 < 0.64f * sum) v[0] = 4.2785f * ch0 - 1.9548f * ch1;
    else if (ch1 < 0.85f * sum) v[0] = 0.5926f * ch0 + 0.1185f * ch1;
    else v[0] = 0.0f;
    return true;
}

#define LTR303_JOBS { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x05, 0x87), {SENSOR_TX(0x86), .rx_len_u16 = 1, .mask_u8 = 0xF0, .value_u8 = 0xA0}), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x85, 0x01), SENSOR_WRITE_WAIT(120, 0x80, 0x01)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(250, 0x84, 0x04, 0x8C), SENSOR_READ(4, 0x88)), \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00)), \
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(120, 0x80, 0x01)), \
    }

const sensor_chip_tst sensor_ltr303_st = {
    .name_pc = "LTR303", .address_u8 = 0x29, .power_up_ms_u16 = 100, .job_ast = LTR303_JOBS,
    .data_size_u16 = 4, SENSOR_CHANNELS({"illuminance", "lx"}), .decode = ltr303_decode,
};

const sensor_chip_tst sensor_ltr329_st = {
    .name_pc = "LTR329", .address_u8 = 0x29, .power_up_ms_u16 = 100, .job_ast = LTR303_JOBS,
    .data_size_u16 = 4, SENSOR_CHANNELS({"illuminance", "lx"}), .decode = ltr303_decode,
};
