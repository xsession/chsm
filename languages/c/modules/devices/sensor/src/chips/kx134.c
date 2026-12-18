/* Kionix KX134-1211 accelerometer (Linux kionix-kx022a, SparkFun KX13X): WHO_AM_I 0x13 = 0x46. Reset (CNTL2 SRST, wait
   until it clears), 100 Hz (ODCNTL OSA 7), operating with DRDYE, +-64 g (CNTL1 0xF8), then wait for DRDY (INS2 bit 4) and read
   6 bytes low byte first from 0x08: 512 LSB/g. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool kx134_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = le16s(d + 2 * i) / 512.0f;
    return true;
}

const sensor_chip_tst sensor_kx134_st = {
    .name_pc = "KX134", .address_u8 = 0x1F, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x46, 0x13)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x1B, 0x00), SENSOR_WRITE_WAIT(2, 0x1C, 0x80), SENSOR_POLL(50, 0x80, 0x00, 0x1C),
                                          SENSOR_WRITE(0x21, 0x07), SENSOR_WRITE(0x1B, 0xF8)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x10, 0x10, 0x17), SENSOR_READ(6, 0x08)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x1B, 0x78)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x1B, 0xF8)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}), .decode = kx134_decode,
};
