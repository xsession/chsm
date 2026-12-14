/* Sensirion: 16-bit commands, words with CRC-8 (0x31, start 0xFF). */
#include "sensor_chips.h"
#include "sensor_math.h"

/* SHT30, SHT31, SHT35: single shot, high repeatability, at most 15.5 ms. */

static bool sht3x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 2)) return false;
    v[0] = -45.0f + 175.0f * be16(d) / 65535.0f;
    v[1] = 100.0f * be16(d + 3) / 65535.0f;
    return true;
}

const sensor_chip_tst sensor_sht30_st = {
    .name_pc = "SHT30", .address_u8 = 0x44, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x30, 0xA2)),                /* soft reset: the chip has no identity */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(16, 0x24, 0x00), SENSOR_READ_ONLY(6)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = sht3x_decode,
};
