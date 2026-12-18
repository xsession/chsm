/* Aosong AHT10 humidity and temperature sensor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* E1 08 00 initialises with the calibration on, then the status has bit 3 set and bit 7 (busy) clear. AC 33 00 measures
   (80 ms, as the AHTxx library waits); 6 bytes: status, 20 bits of humidity (n / 2^20 x 100 %), 20 bits of temperature
   (n / 2^20 x 200 - 50 degC). No CRC, unlike the AHT20. */

static bool aht10_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if ((d[0] & 0x88) != 0x08) return false;
    v[0] = ((uint32_t)(d[3] & 0x0F) << 16 | be16(d + 4)) * (200.0f / 1048576.0f) - 50.0f;
    v[1] = (be24(d + 1) >> 4) * (100.0f / 1048576.0f);
    return true;
}

const sensor_chip_tst sensor_aht10_st = {
    .name_pc = "AHT10", .address_u8 = 0x38, .power_up_ms_u16 = 40,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(20, 0xBA), SENSOR_WRITE_WAIT(10, 0xE1, 0x08, 0x00),
                                          {.rx_len_u16 = 1, .mask_u8 = 0x88, .value_u8 = 0x08, .patience_ms_u16 = 100}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(80, 0xAC, 0x33, 0x00),
                                          {.rx_len_u16 = 1, .mask_u8 = 0x80, .value_u8 = 0x00, .patience_ms_u16 = 100}, SENSOR_READ_ONLY(6)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = aht10_decode,
};
