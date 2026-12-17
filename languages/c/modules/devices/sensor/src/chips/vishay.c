/* Vishay: ultraviolet, ambient light and proximity sensors. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * VEML6075: 100 ms, normal dynamic. Irradiance with the typical responsivities of the data sheet (0.93 and 2.1 counts per
 * uW/cm2 at 50 ms), after what visible and infrared light add is taken away with the maker's coefficients for a sensor
 * without a cover; the UV index with their responses, which are for 50 ms.
 */

static bool veml6075_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    float comp1 = le16(d + 4), comp2 = le16(d + 6);
    (void)cal;
    if (le16(d) == 65535 || le16(d + 2) == 65535) return false;
    float uva = le16(d) - 2.22f * comp1 - 1.33f * comp2, uvb = le16(d + 2) - 2.95f * comp1 - 1.74f * comp2;
    if (uva < 0.0f) uva = 0.0f;
    if (uvb < 0.0f) uvb = 0.0f;
    v[0] = uva / (2.0f * 0.93f);
    v[1] = uvb / (2.0f * 2.1f);
    v[2] = (uva * 0.001461f + uvb * 0.002591f) / 2.0f;
    return true;
}

const sensor_chip_tst sensor_veml6075_st = {
    .name_pc = "VEML6075", .address_u8 = 0x10, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x0C), .rx_len_u16 = 2, .mask_u8 = 0xFF, .value_u8 = 0x26}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x11, 0x00), SENSOR_WRITE_WAIT(120, 0x00, 0x10, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x07), SENSOR_READ(2, 0x09), SENSOR_READ(2, 0x0A), SENSOR_READ(2, 0x0B)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x11, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(120, 0x00, 0x10, 0x00)),
    },
    .data_size_u16 = 8,
    SENSOR_CHANNELS({"ultraviolet_a", "uW/cm2"}, {"ultraviolet_b", "uW/cm2"}, {"uv_index", ""}), .decode = veml6075_decode,
};

/*
 * VEML7700: gain 1/8, 100 ms, 0.5376 lx per count, the whole range without switching. Above about 1000 lx the sensor is
 * not linear; the maker's polynomial for that is left out.
 */

static bool veml7700_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (le16(d) == 65535) return false;
    v[0] = le16(d) * (0.0042f * 8.0f * 16.0f);
    return true;
}

const sensor_chip_tst sensor_veml7700_st = {
    .name_pc = "VEML7700", .address_u8 = 0x10, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x07), .rx_len_u16 = 2, .mask_u8 = 0xFF, .value_u8 = 0x81}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x01, 0x10), SENSOR_WRITE(0x03, 0x00, 0x00), SENSOR_WRITE_WAIT(120, 0x00, 0x00, 0x10)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x04)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x01, 0x10)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(120, 0x00, 0x00, 0x10)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"illuminance", "lx"}), .decode = veml7700_decode,
};

/* VCNL4010 and VCNL4020: one measurement of both on demand, the LED at 200 mA; 0.25 lx per count. */

static bool vcnl4010_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16(d) * 0.25f;
    v[1] = be16(d + 2);
    return true;
}

#define VCNL4010_JOBS { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x21, 0x81)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00), SENSOR_WRITE(0x83, 20), SENSOR_WRITE(0x84, 0x1D)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x18), SENSOR_POLL(250, 0x60, 0x60, 0x80), SENSOR_READ(4, 0x85)), \
    }

const sensor_chip_tst sensor_vcnl4010_st = {
    .name_pc = "VCNL4010", .address_u8 = 0x13, .power_up_ms_u16 = 5, .job_ast = VCNL4010_JOBS,
    .data_size_u16 = 4, SENSOR_CHANNELS({"illuminance", "lx"}, {"proximity_counts", "counts"}), .decode = vcnl4010_decode,
};

const sensor_chip_tst sensor_vcnl4020_st = {
    .name_pc = "VCNL4020", .address_u8 = 0x13, .power_up_ms_u16 = 5, .job_ast = VCNL4010_JOBS,
    .data_size_u16 = 4, SENSOR_CHANNELS({"illuminance", "lx"}, {"proximity_counts", "counts"}), .decode = vcnl4010_decode,
};

/* VCNL4030: light 50 ms with half the sensitivity twice (0.256 lx per count), proximity 16 bits, 8T, 1/40, 200 mA. */

static bool vcnl4030_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (le16(d + 2) == 65535) return false;
    v[0] = le16(d + 2) * (0.064f * 4.0f);
    v[1] = le16(d);
    return true;
}

const sensor_chip_tst sensor_vcnl4030_st = {
    .name_pc = "VCNL4030", .address_u8 = 0x60, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x0E), .rx_len_u16 = 2, .mask_u8 = 0xFF, .value_u8 = 0x80}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x10, 0x03), SENSOR_WRITE(0x04, 0x00, 0x07), SENSOR_WRITE_WAIT(120, 0x03, 0x0E, 0x08)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x08), SENSOR_READ(2, 0x0B)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x11, 0x03), SENSOR_WRITE(0x03, 0x0F, 0x08)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x10, 0x03), SENSOR_WRITE_WAIT(120, 0x03, 0x0E, 0x08)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"illuminance", "lx"}, {"proximity_counts", "counts"}), .decode = vcnl4030_decode,
};

/* VCNL4040: light 80 ms, 0.1 lx per count; proximity 16 bits, 8T, 1/40, 200 mA. */

static bool vcnl4040_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (le16(d + 2) == 65535) return false;
    v[0] = le16(d + 2) * 0.1f;
    v[1] = le16(d);
    return true;
}

const sensor_chip_tst sensor_vcnl4040_st = {
    .name_pc = "VCNL4040", .address_u8 = 0x60, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x0C), .rx_len_u16 = 2, .mask_u8 = 0xFF, .value_u8 = 0x86}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00, 0x00), SENSOR_WRITE(0x04, 0x00, 0x07), SENSOR_WRITE_WAIT(120, 0x03, 0x0E, 0x08)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x08), SENSOR_READ(2, 0x09)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x01, 0x00), SENSOR_WRITE(0x03, 0x0F, 0x08)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00, 0x00), SENSOR_WRITE_WAIT(120, 0x03, 0x0E, 0x08)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"illuminance", "lx"}, {"proximity_counts", "counts"}), .decode = vcnl4040_decode,
};

/* VCNL4200: light 50 ms, 0.024 lx per count; proximity 16 bits, 9T, 1/160, 200 mA. */

static bool vcnl4200_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (le16(d + 2) == 65535) return false;
    v[0] = le16(d + 2) * 0.024f;
    v[1] = le16(d);
    return true;
}

const sensor_chip_tst sensor_vcnl4200_st = {
    .name_pc = "VCNL4200", .address_u8 = 0x51, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x0E), .rx_len_u16 = 2, .mask_u8 = 0xFF, .value_u8 = 0x58}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00, 0x01), SENSOR_WRITE(0x04, 0x00, 0x07), SENSOR_WRITE_WAIT(100, 0x03, 0x0A, 0x08)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x08), SENSOR_READ(2, 0x09)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x01, 0x01), SENSOR_WRITE(0x03, 0x0B, 0x08)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00, 0x01), SENSOR_WRITE_WAIT(100, 0x03, 0x0A, 0x08)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"illuminance", "lx"}, {"proximity_counts", "counts"}), .decode = vcnl4200_decode,
};
