/* TI humidity sensors. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define WORD_ID(HIGH, LOW, ...) \
    {SENSOR_TX(__VA_ARGS__), .rx_len_u16 = 2, .at_u8 = 0, .mask_u8 = 0xFF, .value_u8 = (HIGH)}, \
    {SENSOR_TX(__VA_ARGS__), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0xFF, .value_u8 = (LOW)}

/* HDC1008, HDC1080: writing the pointer 0 measures both, 14 bits, 12.85 ms typically. */

static bool hdc10xx_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16(d) * (165.0f / 65536.0f) - 40.0f;
    v[1] = be16(d + 2) * (100.0f / 65536.0f);
    return (d[1] & 0x03) == 0;                                                      /* always 0, unless nothing was ready */
}

#define HDC10XX_JOBS(ID_LOW) \
    .address_u8 = 0x40, .power_up_ms_u16 = 15, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(WORD_ID(0x54, 0x49, 0xFE), WORD_ID(0x10, ID_LOW, 0xFF)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x02, 0x10, 0x00)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(20, 0x00), SENSOR_READ_ONLY(4)), \
    }, \
    .data_size_u16 = 4, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = hdc10xx_decode

const sensor_chip_tst sensor_hdc1008_st = {
    .name_pc = "HDC1008", HDC10XX_JOBS(0x00),
};

const sensor_chip_tst sensor_hdc1080_st = {
    .name_pc = "HDC1080", HDC10XX_JOBS(0x50),
};

/* HDC3020, HDC3021, HDC3022: one measurement with the least noise, at most 14.1 ms. */

static bool hdc302x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 2)) return false;
    v[0] = -45.0f + 175.0f * be16(d) / 65535.0f;
    v[1] = 100.0f * be16(d + 3) / 65535.0f;
    return true;
}

#define HDC302X_JOBS \
    .address_u8 = 0x44, .power_up_ms_u16 = 5, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x30, 0x93), SENSOR_WRITE_WAIT(5, 0x30, 0xA2), WORD_ID(0x30, 0x00, 0x37, 0x81)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x30, 0x41)),                 /* clear the reset flag: the ALERT pin goes low */ \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(16, 0x24, 0x00), SENSOR_READ_ONLY(6)), \
    }, \
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = hdc302x_decode

const sensor_chip_tst sensor_hdc3020_st = {
    .name_pc = "HDC3020", HDC302X_JOBS,
};

const sensor_chip_tst sensor_hdc3021_st = {
    .name_pc = "HDC3021", HDC302X_JOBS,
};

const sensor_chip_tst sensor_hdc3022_st = {
    .name_pc = "HDC3022", HDC302X_JOBS,
};
