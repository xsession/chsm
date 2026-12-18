/* Seeed Grove HM3301 laser dust sensor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* 0x88 selects I2C; a read gives 29 bytes: 14 words, high byte first, and the low byte of the sum of the 28 bytes before.
   Words 5..7 are PM1.0, PM2.5, PM10 in the atmosphere (ug/m3), as Seeed's and ESPHome's drivers read them. No identity:
   the checksum has to fit. */

static bool hm3301_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    uint8_t sum = 0;
    (void)cal;
    for (uint8_t i = 0; i < 28; i++) sum = (uint8_t)(sum + d[i]);
    if (sum != d[28]) return false;
    for (uint8_t i = 0; i < 3; i++) v[i] = be16(d + 10 + 2 * i);
    return true;
}

const sensor_chip_tst sensor_hm3301_st = {
    .name_pc = "HM3301", .address_u8 = 0x40, .power_up_ms_u16 = 100,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(1100, 0x88), {.rx_len_u16 = 29, .at_u8 = 0, .mask_u8 = 0xFF, .value_u8 = 0x00}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(29, 0x88)),
    },
    .data_size_u16 = 29, SENSOR_CHANNELS({"pm1", "ug/m3"}, {"pm25", "ug/m3"}, {"pm10", "ug/m3"}), .decode = hm3301_decode,
};
