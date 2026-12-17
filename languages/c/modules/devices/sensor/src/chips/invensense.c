/* InvenSense (TDK) accelerometers with gyroscope. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define ACCELERATION    {"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}
#define ANGULAR_RATE    {"angular_rate_x", "deg/s"}, {"angular_rate_y", "deg/s"}, {"angular_rate_z", "deg/s"}

/* MPU6050: +-4 g (8192 LSB/g), +-500 deg/s (65.5 LSB per deg/s), filter at 44 Hz, 100 Hz. Acceleration, temperature and
   angular rate are 14 bytes from 0x3B, high byte first. */

static bool mpu6050_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) {
        v[i] = (float)be16s(d + 2 * i) / 8192.0f;
        v[3 + i] = (float)be16s(d + 8 + 2 * i) / 65.5f;
    }
    v[6] = (float)be16s(d + 6) / 340.0f + 36.53f;
    return true;
}

const sensor_chip_tst sensor_mpu6050_st = {
    .name_pc = "MPU6050", .address_u8 = 0x68, .power_up_ms_u16 = 100,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x68, 0x75)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(100, 0x6B, 0x80), SENSOR_WRITE_WAIT(30, 0x6B, 0x01), SENSOR_WRITE(0x1A, 0x03),
                                          SENSOR_WRITE(0x19, 0x09), SENSOR_WRITE(0x1B, 0x08), SENSOR_WRITE_WAIT(20, 0x1C, 0x08)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(14, 0x3B)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x6B, 0x41)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(50, 0x6B, 0x01)),
    },
    .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = mpu6050_decode,
};

/* ICM-20649: +-16 g (2048 LSB/g), +-2000 deg/s (16.4 LSB per deg/s). ICM-20948: +-8 g (4096 LSB/g), +-1000 deg/s
   (32.8 LSB per deg/s). Both at 102 Hz. Acceleration, angular rate and temperature are 14 bytes from 0x2D, high byte
   first; 333.87 LSB/degC around 21 degC. Register 0x7F chooses the bank. */

static void icm_values(const uint8_t *d, float per_g, float per_degree, float *v)
{
    for (uint8_t i = 0; i < 3; i++) {
        v[i] = (float)be16s(d + 2 * i) / per_g;
        v[3 + i] = (float)be16s(d + 6 + 2 * i) / per_degree;
    }
    v[6] = (float)be16s(d + 12) / 333.87f + 21.0f;
}

static bool icm20649_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    icm_values(d, 2048.0f, 16.4f, v);
    return true;
}

#define ICM_SET_UP \
    SENSOR_WRITE(0x7F, 0x00), SENSOR_WRITE_WAIT(50, 0x06, 0x80), SENSOR_WRITE_WAIT(30, 0x06, 0x01), SENSOR_WRITE(0x7F, 0x20), \
    SENSOR_WRITE(0x00, 0x0A), SENSOR_WRITE(0x01, 0x1D), SENSOR_WRITE(0x10, 0x00, 0x0A), SENSOR_WRITE(0x14, 0x1D)

const sensor_chip_tst sensor_icm20649_st = {
    .name_pc = "ICM-20649", .address_u8 = 0x68, .power_up_ms_u16 = 100,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x7F, 0x00), SENSOR_ID(0xE1, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(ICM_SET_UP, SENSOR_WRITE_WAIT(20, 0x7F, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x01, 0x01, 0x1A), SENSOR_READ(14, 0x2D)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x06, 0x41)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(30, 0x06, 0x01)),
    },
    .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = icm20649_decode,
};

/* The ICM-20948's magnetometer, an AK09916 (0.15 uT/LSB, low byte first), is read by the chip itself: its I2C master
   starts it through slave 4 (CNTL2 = 8: 100 Hz) and copies status 1, the data and status 2, nine bytes from 0x10, behind
   the temperature. Its Y and Z axes point against those of the other two. */

static bool icm20948_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (d[22] & 0x08) return false;                             /* magnetic overflow */
    icm_values(d, 4096.0f, 32.8f, v);
    for (uint8_t i = 0; i < 3; i++) v[7 + i] = (float)le16s(d + 15 + 2 * i) * 0.15f;
    return true;
}

const sensor_chip_tst sensor_icm20948_st = {
    .name_pc = "ICM-20948", .address_u8 = 0x69, .power_up_ms_u16 = 100,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x7F, 0x00), SENSOR_ID(0xEA, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(ICM_SET_UP,
                                          SENSOR_WRITE(0x7F, 0x00), SENSOR_WRITE(0x03, 0x20), SENSOR_WRITE(0x7F, 0x30),
                                          SENSOR_WRITE(0x01, 0x17), SENSOR_WRITE(0x13, 0x0C, 0x31), SENSOR_WRITE(0x16, 0x08),
                                          SENSOR_WRITE(0x15, 0x80), SENSOR_WRITE(0x7F, 0x00), SENSOR_POLL(50, 0x50, 0x40, 0x17),
                                          SENSOR_WRITE(0x7F, 0x30), SENSOR_WRITE(0x03, 0x8C, 0x10), SENSOR_WRITE(0x05, 0x89),
                                          SENSOR_WRITE_WAIT(30, 0x7F, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x01, 0x01, 0x1A), SENSOR_READ(23, 0x2D)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x06, 0x41)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(30, 0x06, 0x01)),
    },
    .data_size_u16 = 23,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"},
                    {"magnetic_field_x", "uT"}, {"magnetic_field_y", "uT"}, {"magnetic_field_z", "uT"}),
    .decode = icm20948_decode,
};
