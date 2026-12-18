/* ST LSM6DSV16X (data sheet DS13510; ST lsm6dsv16x-pid): WHO_AM_I 0x0F = 0x70. Software reset (CTRL3 bit 0, clears itself),
   then IF_INC and BDU (0x44), accelerometer and gyroscope at 120 Hz high-performance (code 6), +-16 g (CTRL8 = 3), +-2000 deg/s
   (CTRL6 = 4). Wait for XLDA and GDA, then 14 bytes from 0x20 low byte first: temperature, gyroscope, accelerometer. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool lsm6dsv16x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) {
        v[i] = le16s(d + 8 + 2 * i) * 0.000488f;
        v[3 + i] = le16s(d + 2 + 2 * i) * 0.070f;
    }
    v[6] = le16s(d) / 256.0f + 25.0f;
    return true;
}

const sensor_chip_tst sensor_lsm6dsv16x_st = {
    .name_pc = "LSM6DSV16X", .address_u8 = 0x6A, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x70, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x12, 0x01), SENSOR_POLL(50, 0x01, 0x00, 0x12), SENSOR_WRITE(0x12, 0x44),
                                          SENSOR_WRITE(0x17, 0x03), SENSOR_WRITE(0x15, 0x04), SENSOR_WRITE(0x10, 0x06),
                                          SENSOR_WRITE_WAIT(30, 0x11, 0x06)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x03, 0x03, 0x1E), SENSOR_READ(14, 0x20)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x10, 0x00), SENSOR_WRITE(0x11, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x10, 0x06), SENSOR_WRITE_WAIT(30, 0x11, 0x06)),
    },
    .data_size_u16 = 14,
    SENSOR_CHANNELS({"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"},
                    {"angular_rate_x", "deg/s"}, {"angular_rate_y", "deg/s"}, {"angular_rate_z", "deg/s"}, {"temperature", "degC"}),
    .decode = lsm6dsv16x_decode,
};
