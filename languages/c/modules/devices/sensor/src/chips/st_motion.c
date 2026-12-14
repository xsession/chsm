/* ST accelerometers, gyroscopes, magnetometers and their combinations. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* LIS3DH, acceleration: +-2 g, high resolution (12 bits, left-justified, 1 mg/LSB), 100 Hz. */

static bool lis3dh_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)(le16s(d + 2 * i) >> 4) * 0.001f;
    return true;
}

const sensor_chip_tst sensor_lis3dh_st = {
    .name_pc = "LIS3DH", .address_u8 = 0x18, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x33, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x57), SENSOR_WRITE(0x23, 0x88)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x07)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS({"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}), .decode = lis3dh_decode,
};
