/* Sensirion SPS30 particulate matter sensor over I2C (SEL to GND). */
#include "sensor_chips.h"
#include "sensor_math.h"

/* 16-bit commands, words with CRC-8 (0x31, start 0xFF). 0x0010 with 0x0300 measures once a second, answering big-endian
   IEEE754 floats; 0x0202 says whether there are new values (0x0001), 0x0300 reads them: mass PM1.0, 2.5, 4.0, 10 (ug/m3),
   number PM0.5, 1.0, 2.5, 4.0, 10 (#/cm3), typical particle size (um), each float as two words. 0x0104 stops. The chip
   answers at once; after start and stop the maker's library waits 20 ms. Identity: the data-ready flag word (0x0000 or
   0x0001) has a high byte of 0. */

#define COMMAND(MS, WORD, ...)      SENSOR_WRITE_WAIT(MS, (WORD) >> 8, (WORD) & 0xFF, ##__VA_ARGS__)

static float sps30_float(const uint8_t *d)
{
    union { uint32_t u; float f; } bits;
    bits.u = (uint32_t)be16(d) << 16 | be16(d + 3);
    return bits.f;
}

static bool sps30_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 20)) return false;
    for (uint8_t i = 0; i < 10; i++) v[i] = sps30_float(d + 6 * i);
    return true;
}

const sensor_chip_tst sensor_sps30_st = {
    .name_pc = "SPS30", .address_u8 = 0x69, .power_up_ms_u16 = 50,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x02, 0x02), .rx_len_u16 = 3, .at_u8 = 0, .mask_u8 = 0xFF, .value_u8 = 0x00}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(COMMAND(20, 0x0010, 0x03, 0x00, 0xAC)),
        [SENSOR_MEASURE]   = SENSOR_STEPS({SENSOR_TX(0x02, 0x02), .rx_len_u16 = 3, .at_u8 = 1, .mask_u8 = 0xFF, .value_u8 = 0x01,
                                           .patience_ms_u16 = 1500},
                                          SENSOR_READ(60, 0x03, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(COMMAND(20, 0x0104), COMMAND(5, 0x1001)),
        [SENSOR_WAKE]      = SENSOR_STEPS(COMMAND(5, 0x1103), COMMAND(5, 0x1103), COMMAND(20, 0x0010, 0x03, 0x00, 0xAC)),
    },
    .data_size_u16 = 60,
    SENSOR_CHANNELS({"pm1", "ug/m3"}, {"pm25", "ug/m3"}, {"pm4", "ug/m3"}, {"pm10", "ug/m3"}, {"particles05", "#/cm3"},
                    {"particles1", "#/cm3"}, {"particles25", "#/cm3"}, {"particles4", "#/cm3"}, {"particles10", "#/cm3"},
                    {"typical_size", "um"}),
    .decode = sps30_decode,
};
