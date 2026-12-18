/* MEMSIC MMC5983MA magnetometer (data sheet rev A; SparkFun MMC5983MA library): product ID 0x2F = 0x30. Software reset
   (Ctrl1 0x80, 10 ms), then per measurement TM_M (Ctrl0 0x01), poll Meas_M_Done (status bit 0, 8 ms at BW 100 Hz), read
   7 bytes from 0x00: 18 bits, 131072 at no field, 16384 counts per gauss (100 uT). */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool mmc5983ma_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) {
        uint32_t raw = (uint32_t)be16(d + 2 * i) << 2 | (d[6] >> (6 - 2 * i) & 3);
        v[i] = ((int32_t)raw - 131072) * (100.0f / 16384.0f);
    }
    return true;
}

const sensor_chip_tst sensor_mmc5983ma_st = {
    .name_pc = "MMC5983MA", .address_u8 = 0x30, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x30, 0x2F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(15, 0x0A, 0x80), SENSOR_WRITE(0x0A, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x09, 0x01), SENSOR_POLL(33, 0x01, 0x01, 0x08), SENSOR_READ(7, 0x00)),
    },
    .data_size_u16 = 7, SENSOR_CHANNELS({"magnetic_field_x", "uT"}, {"magnetic_field_y", "uT"}, {"magnetic_field_z", "uT"}),
    .decode = mmc5983ma_decode,
};
