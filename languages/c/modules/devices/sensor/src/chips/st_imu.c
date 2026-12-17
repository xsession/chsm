/* ST accelerometers with gyroscope, gyroscopes and high-g accelerometers. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define ACCELERATION    {"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}
#define ANGULAR_RATE    {"angular_rate_x", "deg/s"}, {"angular_rate_y", "deg/s"}, {"angular_rate_z", "deg/s"}

static void axes(const uint8_t *d, float scale, float *v)
{
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) * scale;
}

/* LSM6 family: both at 104 Hz, +-4 g (0.122 mg/LSB), +-1000 deg/s (35 mdps/LSB), block data update. The data are
   temperature, angular rate and acceleration, 14 bytes from 0x20. Parts differ in identity and temperature scale. */

static bool lsm6_decode(const uint8_t *d, float g, float temperature, float *v)
{
    axes(d + 8, g, v);
    axes(d + 2, 0.035f, v + 3);
    v[6] = (float)le16s(d) / temperature + 25.0f;
    return true;
}

static bool lsm6ds3_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    return lsm6_decode(d, 0.000122f, 16.0f, v);
}

static bool lsm6dso_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    return lsm6_decode(d, 0.000122f, 256.0f, v);
}

#define LSM6_JOBS(ID) \
    { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(ID, 0x0F)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x12, 0x01), SENSOR_POLL(20, 0x01, 0x00, 0x12), SENSOR_WRITE(0x12, 0x44), \
                                          SENSOR_WRITE(0x10, 0x48), SENSOR_WRITE(0x11, 0x48)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(100, 0x07, 0x07, 0x1E), SENSOR_READ(14, 0x20)), \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x10, 0x00), SENSOR_WRITE(0x11, 0x00)), \
    }

const sensor_chip_tst sensor_lsm6ds33_st = {
    .name_pc = "LSM6DS33", .address_u8 = 0x6A, .power_up_ms_u16 = 20, .job_ast = LSM6_JOBS(0x69), .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = lsm6ds3_decode,
};

const sensor_chip_tst sensor_lsm6ds3_st = {
    .name_pc = "LSM6DS3", .address_u8 = 0x6A, .power_up_ms_u16 = 20, .job_ast = LSM6_JOBS(0x69), .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = lsm6ds3_decode,
};

const sensor_chip_tst sensor_lsm6ds3trc_st = {
    .name_pc = "LSM6DS3TR-C", .address_u8 = 0x6A, .power_up_ms_u16 = 20, .job_ast = LSM6_JOBS(0x6A), .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = lsm6dso_decode,
};

const sensor_chip_tst sensor_lsm6dsl_st = {
    .name_pc = "LSM6DSL", .address_u8 = 0x6A, .power_up_ms_u16 = 20, .job_ast = LSM6_JOBS(0x6A), .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = lsm6dso_decode,
};

const sensor_chip_tst sensor_lsm6dso_st = {
    .name_pc = "LSM6DSO", .address_u8 = 0x6A, .power_up_ms_u16 = 20, .job_ast = LSM6_JOBS(0x6C), .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = lsm6dso_decode,
};

const sensor_chip_tst sensor_lsm6dsox_st = {
    .name_pc = "LSM6DSOX", .address_u8 = 0x6A, .power_up_ms_u16 = 20, .job_ast = LSM6_JOBS(0x6C), .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = lsm6dso_decode,
};

const sensor_chip_tst sensor_ism330dhcx_st = {
    .name_pc = "ISM330DHCX", .address_u8 = 0x6A, .power_up_ms_u16 = 20, .job_ast = LSM6_JOBS(0x6B), .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = lsm6dso_decode,
};

/* LSM6DSO32: +-32 g, 0.976 mg/LSB. Its identity is the LSM6DSO's, whose scales are half as large: the two cannot be told
   apart. */

static bool lsm6dso32_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    return lsm6_decode(d, 0.000976f, 256.0f, v);
}

const sensor_chip_tst sensor_lsm6dso32_st = {
    .name_pc = "LSM6DSO32", .address_u8 = 0x6A, .power_up_ms_u16 = 20,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x6C, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x12, 0x01), SENSOR_POLL(20, 0x01, 0x00, 0x12), SENSOR_WRITE(0x12, 0x44),
                                          SENSOR_WRITE(0x10, 0x44), SENSOR_WRITE(0x11, 0x48)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(100, 0x07, 0x07, 0x1E), SENSOR_READ(14, 0x20)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x10, 0x00), SENSOR_WRITE(0x11, 0x00)),
    },
    .data_size_u16 = 14,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = lsm6dso32_decode,
};

/* LSM9DS1, accelerometer and gyroscope: 119 Hz, +-500 deg/s (17.5 mdps/LSB), +-4 g (0.122 mg/LSB), 16 LSB/degC.
   Temperature and angular rate are 8 bytes from 0x15 with the status between them, so 9. */

static bool lsm9ds1_imu_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    axes(d + 9, 0.000122f, v);
    axes(d + 3, 0.0175f, v + 3);
    v[6] = (float)le16s(d) / 16.0f + 25.0f;
    return true;
}

const sensor_chip_tst sensor_lsm9ds1_imu_st = {
    .name_pc = "LSM9DS1", .address_u8 = 0x6B, .power_up_ms_u16 = 20,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x68, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x22, 0x05), SENSOR_WRITE(0x22, 0x44), SENSOR_WRITE(0x20, 0x70),
                                          SENSOR_WRITE(0x10, 0x68)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x03, 0x03, 0x17), SENSOR_READ(9, 0x15), SENSOR_READ(6, 0x28)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x10, 0x00), SENSOR_WRITE(0x20, 0x00)),
    },
    .data_size_u16 = 15,
    SENSOR_CHANNELS(ACCELERATION, ANGULAR_RATE, {"temperature", "degC"}), .decode = lsm9ds1_imu_decode,
};

/* L3GD20H and the gyroscope of the LSM9DS0: +-500 deg/s, 17.5 mdps/LSB, 100 and 95 Hz. */

static bool gyroscope_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    axes(d, 0.0175f, v);
    return true;
}

#define GYROSCOPE_JOBS(ID) \
    { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(ID, 0x0F)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x0F), SENSOR_WRITE(0x23, 0x90)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8)), \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x07)), \
    }

const sensor_chip_tst sensor_l3gd20h_st = {
    .name_pc = "L3GD20H", .address_u8 = 0x6B, .power_up_ms_u16 = 20, .job_ast = GYROSCOPE_JOBS(0xD7), .data_size_u16 = 6,
    SENSOR_CHANNELS(ANGULAR_RATE), .decode = gyroscope_decode,
};

const sensor_chip_tst sensor_lsm9ds0_gyroscope_st = {
    .name_pc = "LSM9DS0 gyroscope", .address_u8 = 0x6B, .power_up_ms_u16 = 20, .job_ast = GYROSCOPE_JOBS(0xD4), .data_size_u16 = 6,
    SENSOR_CHANNELS(ANGULAR_RATE), .decode = gyroscope_decode,
};

/* LSM9DS0, accelerometer and magnetometer: 100 Hz, +-4 g (0.122 mg/LSB), 50 Hz, +-4 G (0.16 mG/LSB). Its thermometer
   has no documented zero, so it is not read. */

static bool lsm9ds0_motion_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    axes(d + 6, 0.000122f, v);
    axes(d, 0.016f, v + 3);
    return true;
}

const sensor_chip_tst sensor_lsm9ds0_motion_st = {
    .name_pc = "LSM9DS0", .address_u8 = 0x1D, .power_up_ms_u16 = 20,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x49, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x6F), SENSOR_WRITE(0x21, 0x08), SENSOR_WRITE(0x24, 0x70),
                                          SENSOR_WRITE(0x25, 0x20), SENSOR_WRITE(0x26, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(60, 0x08, 0x08, 0x07), SENSOR_READ(6, 0x88), SENSOR_POLL(50, 0x08, 0x08, 0x27),
                                          SENSOR_READ(6, 0xA8)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x07), SENSOR_WRITE(0x26, 0x02)),
    },
    .data_size_u16 = 12,
    SENSOR_CHANNELS(ACCELERATION, {"magnetic_field_x", "uT"}, {"magnetic_field_y", "uT"}, {"magnetic_field_z", "uT"}),
    .decode = lsm9ds0_motion_decode,
};

/* LIS331HH: +-24 g, 12 bits left-justified, 12 mg/LSB. H3LIS331DL: +-100 g, 49 mg/LSB. Both at 100 Hz; the identity is
   the same, so one cannot be told from the other. */

static bool lis331hh_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    axes(d, 0.012f / 16.0f, v);
    return true;
}

static bool h3lis331dl_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    axes(d, 0.049f / 16.0f, v);
    return true;
}

const sensor_chip_tst sensor_lis331hh_st = {
    .name_pc = "LIS331HH", .address_u8 = 0x18, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x32, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x23, 0xB0), SENSOR_WRITE(0x20, 0x2F)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x07)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS(ACCELERATION), .decode = lis331hh_decode,
};

const sensor_chip_tst sensor_h3lis331dl_st = {
    .name_pc = "H3LIS331DL", .address_u8 = 0x18, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x32, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x23, 0x80), SENSOR_WRITE(0x20, 0x2F)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x07)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS(ACCELERATION), .decode = h3lis331dl_decode,
};

/* LIS2DH12: +-2 g, high resolution (1 mg/LSB), 100 Hz; temperature in 10 bits of 0.25 degC around 25 degC. */

static bool lis2dh12_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)(le16s(d + 2 * i) >> 4) * 0.001f;
    v[3] = (float)le16s(d + 6) / 256.0f + 25.0f;
    return true;
}

const sensor_chip_tst sensor_lis2dh12_st = {
    .name_pc = "LIS2DH12", .address_u8 = 0x18, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x33, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x1F, 0xC0), SENSOR_WRITE(0x23, 0x88), SENSOR_WRITE(0x20, 0x57)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8), SENSOR_READ(2, 0x8C)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x07)),
    },
    .data_size_u16 = 8,
    SENSOR_CHANNELS(ACCELERATION, {"temperature", "degC"}), .decode = lis2dh12_decode,
};

/* LSM303AGR, accelerometer: as the LIS2DH12, but 0.98 mg/LSB. */

static bool lsm303agr_accelerometer_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)(le16s(d + 2 * i) >> 4) * 0.00098f;
    v[3] = (float)le16s(d + 6) / 256.0f + 25.0f;
    return true;
}

const sensor_chip_tst sensor_lsm303agr_accelerometer_st = {
    .name_pc = "LSM303AGR accelerometer", .address_u8 = 0x19, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x33, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x1F, 0xC0), SENSOR_WRITE(0x23, 0x88), SENSOR_WRITE(0x20, 0x57)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8), SENSOR_READ(2, 0x8C)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x07)),
    },
    .data_size_u16 = 8,
    SENSOR_CHANNELS(ACCELERATION, {"temperature", "degC"}), .decode = lsm303agr_accelerometer_decode,
};

/* LSM303DLHC, accelerometer: +-2 g, high resolution (1 mg/LSB), 100 Hz. The data sheet has no identity register; the
   part answers 0x33 at 0x0F, but the driver only looks for the value CTRL_REG1 holds after it was written. */

static bool lsm303dlhc_accelerometer_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)(le16s(d + 2 * i) >> 4) * 0.001f;
    return true;
}

const sensor_chip_tst sensor_lsm303dlhc_accelerometer_st = {
    .name_pc = "LSM303DLHC accelerometer", .address_u8 = 0x19, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x57), SENSOR_ID(0x57, 0x20)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x23, 0x88)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x07)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x57)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS(ACCELERATION), .decode = lsm303dlhc_accelerometer_decode,
};
