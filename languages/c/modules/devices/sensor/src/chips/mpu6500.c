/* InvenSense MPU-6500, ICM-20602, ICM-20689 (Linux inv_mpu6050, PX4 invensense drivers): WHO_AM_I 0x75 = 0x70 / 0x12 / 0x98.
   Reset (PWR_MGMT_1 0x80, 100 ms), wake with the PLL (0x01, 35 ms), DLPF 1 and 100 Hz (SMPLRT_DIV 9), +-2000 deg/s, +-16 g.
   14 bytes from 0x3B, high byte first: acceleration (2048 LSB/g), temperature, angular rate (16.4 LSB per deg/s). */
#include "sensor_chips.h"
#include "sensor_math.h"

static void mpu6500_axes(const uint8_t *d, float *v)
{
    for (uint8_t i = 0; i < 3; i++) {
        v[i] = be16s(d + 2 * i) / 2048.0f;
        v[3 + i] = be16s(d + 8 + 2 * i) / 16.4f;
    }
}

static bool mpu6500_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    mpu6500_axes(d, v);
    v[6] = be16s(d + 6) / 333.87f + 21.0f;
    return true;
}

static bool icm20602_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    mpu6500_axes(d, v);
    v[6] = be16s(d + 6) / 326.8f + 25.0f;
    return true;
}

#define MPU6500_JOBS(ID) \
    .address_u8 = 0x68, .power_up_ms_u16 = 100, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(ID, 0x75)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(100, 0x6B, 0x80), SENSOR_WRITE_WAIT(35, 0x6B, 0x01), SENSOR_WRITE(0x6C, 0x00), \
                                          SENSOR_WRITE(0x1A, 0x01), SENSOR_WRITE(0x19, 0x09), SENSOR_WRITE(0x1B, 0x18), \
                                          SENSOR_WRITE(0x1C, 0x18), SENSOR_WRITE_WAIT(20, 0x1D, 0x01)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(14, 0x3B)), \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x6B, 0x41)), \
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(35, 0x6B, 0x01)), \
    }, \
    .data_size_u16 = 14, \
    SENSOR_CHANNELS({"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}, \
                    {"angular_rate_x", "deg/s"}, {"angular_rate_y", "deg/s"}, {"angular_rate_z", "deg/s"}, {"temperature", "degC"})

const sensor_chip_tst sensor_mpu6500_st = {
    .name_pc = "MPU6500", MPU6500_JOBS(0x70), .decode = mpu6500_decode,
};

const sensor_chip_tst sensor_icm20602_st = {
    .name_pc = "ICM20602", MPU6500_JOBS(0x12), .decode = icm20602_decode,
};

const sensor_chip_tst sensor_icm20689_st = {
    .name_pc = "ICM20689", MPU6500_JOBS(0x98), .decode = icm20602_decode,
};
