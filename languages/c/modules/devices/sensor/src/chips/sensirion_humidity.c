/* Sensirion humidity sensors of the newer families: words with CRC-8 (0x31, start 0xFF). */
#include "sensor_chips.h"
#include "sensor_math.h"

/* SHTC3: sleeps between the measurements; normal mode, temperature first, without holding the clock: at most 12.1 ms. */

static bool shtc3_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 2)) return false;
    v[0] = -45.0f + 175.0f * be16(d) / 65536.0f;
    v[1] = 100.0f * be16(d + 3) / 65536.0f;
    return true;
}

const sensor_chip_tst sensor_shtc3_st = {
    .name_pc = "SHTC3", .address_u8 = 0x70, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(1, 0x35, 0x17),
            {SENSOR_TX(0xEF, 0xC8), .rx_len_u16 = 3, .at_u8 = 0, .mask_u8 = 0x08, .value_u8 = 0x08},
            {SENSOR_TX(0xEF, 0xC8), .rx_len_u16 = 3, .at_u8 = 1, .mask_u8 = 0x3F, .value_u8 = 0x07}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(1, 0x35, 0x17), SENSOR_WRITE_WAIT(13, 0x78, 0x66), SENSOR_READ_ONLY(6),
                                          SENSOR_WRITE(0xB0, 0x98)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = shtc3_decode,
};

/* SHT40, SHT41, SHT45: high precision, at most 8.3 ms. No identity: the checksums tell that it is one. */

static bool sht4x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 2)) return false;
    float humidity = -6.0f + 125.0f * be16(d + 3) / 65535.0f;
    v[0] = -45.0f + 175.0f * be16(d) / 65535.0f;
    v[1] = humidity < 0.0f ? 0.0f : humidity > 100.0f ? 100.0f : humidity;
    return true;
}

#define SHT4X_JOBS \
    .address_u8 = 0x44, .power_up_ms_u16 = 2, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x94)),          /* soft reset */ \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(9, 0xFD), SENSOR_READ_ONLY(6)), \
    }, \
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = sht4x_decode

const sensor_chip_tst sensor_sht40_st = {
    .name_pc = "SHT40", SHT4X_JOBS,
};

const sensor_chip_tst sensor_sht41_st = {
    .name_pc = "SHT41", SHT4X_JOBS,
};

const sensor_chip_tst sensor_sht45_st = {
    .name_pc = "SHT45", SHT4X_JOBS,
};
