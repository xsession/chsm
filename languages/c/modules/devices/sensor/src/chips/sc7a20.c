/* Silan SC7A20 accelerometer (data sheet v0.4; Linux st_accel_core.c): WHO_AM_I 0x0F = 0x11, the LIS2DH's registers.
   100 Hz, all axes (CTRL_REG1 0x57), BDU, +-4 g, high resolution (CTRL_REG4 0x98): 2 mg per digit, 12 bits on the left.
   Bit 7 of the sub-address lets the address advance. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool sc7a20_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (le16s(d + 2 * i) >> 4) * 0.002f;
    return true;
}

const sensor_chip_tst sensor_sc7a20_st = {
    .name_pc = "SC7A20", .address_u8 = 0x18, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x11, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x23, 0x98), SENSOR_WRITE_WAIT(20, 0x20, 0x57)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x07)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(20, 0x20, 0x57)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}), .decode = sc7a20_decode,
};
