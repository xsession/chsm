/* Aosong AHT21 (data sheet V1.0 2021; Adafruit AHTX0): the AHT20's protocol. After at least 100 ms from power-on the status
   must have bits 4 and 3 set; measure with AC 33 00, 80 ms, then status, 20 bits of humidity, 20 bits of temperature and a
   CRC-8 (polynomial 0x31, start 0xFF). In the tree this can go into aosong.c beside the DHT20 with AHT20_MEASURE. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool aht21_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if ((d[0] & 0x80) != 0 || sensor_crc8(d, 6, 0x31, 0xFF) != d[6]) return false;
    v[0] = ((uint32_t)(d[3] & 0x0F) << 16 | be16(d + 4)) * (200.0f / 1048576.0f) - 50.0f;
    v[1] = (be24(d + 1) >> 4) * (100.0f / 1048576.0f);
    return true;
}

const sensor_chip_tst sensor_aht21_st = {
    .name_pc = "AHT21", .address_u8 = 0x38, .power_up_ms_u16 = 100,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x71), .rx_len_u16 = 1, .mask_u8 = 0x18, .value_u8 = 0x18, .pause_ms_u16 = 10}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(80, 0xAC, 0x33, 0x00),
                                          {.rx_len_u16 = 1, .mask_u8 = 0x80, .value_u8 = 0x00, .patience_ms_u16 = 100}, SENSOR_READ_ONLY(7)),
    },
    .data_size_u16 = 7, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = aht21_decode,
};
