/* ST magnetometers. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define MAGNETIC_FIELD  {"magnetic_field_x", "uT"}, {"magnetic_field_y", "uT"}, {"magnetic_field_z", "uT"}

/* LIS3MDL: +-16 G (1711 LSB/G), 80 Hz, ultra-high performance, 8 LSB/degC around 25 degC. */

static bool lis3mdl_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) * (100.0f / 1711.0f);
    v[3] = (float)le16s(d + 6) / 8.0f + 25.0f;
    return true;
}

const sensor_chip_tst sensor_lis3mdl_st = {
    .name_pc = "LIS3MDL", .address_u8 = 0x1C, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x3D, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x21, 0x04), SENSOR_WRITE(0x20, 0xFC), SENSOR_WRITE(0x21, 0x60),
                                          SENSOR_WRITE(0x23, 0x0C), SENSOR_WRITE(0x24, 0x40), SENSOR_WRITE(0x22, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8), SENSOR_READ(2, 0xAE)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x22, 0x03)),
    },
    .data_size_u16 = 8,
    SENSOR_CHANNELS(MAGNETIC_FIELD, {"temperature", "degC"}), .decode = lis3mdl_decode,
};

/* LSM9DS1, magnetometer: +-16 G (0.58 mG/LSB), 80 Hz, ultra-high performance, temperature compensated. */

static bool lsm9ds1_magnetic_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) * 0.058f;
    return true;
}

const sensor_chip_tst sensor_lsm9ds1_magnetic_st = {
    .name_pc = "LSM9DS1 magnetometer", .address_u8 = 0x1E, .power_up_ms_u16 = 20,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x3D, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x21, 0x04), SENSOR_WRITE(0x20, 0xFC), SENSOR_WRITE(0x21, 0x60),
                                          SENSOR_WRITE(0x23, 0x0C), SENSOR_WRITE(0x24, 0x40), SENSOR_WRITE(0x22, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x27), SENSOR_READ(6, 0xA8)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x22, 0x03)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS(MAGNETIC_FIELD), .decode = lsm9ds1_magnetic_decode,
};

/* LIS2MDL and the magnetometer of the LSM303AGR: 1.5 mG/LSB, 100 Hz, temperature compensated. */

static bool lis2mdl_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) * 0.15f;
    v[3] = (float)le16s(d + 6) / 8.0f + 25.0f;
    return true;
}

static bool lsm303agr_magnetic_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) * 0.15f;
    return true;
}

const sensor_chip_tst sensor_lis2mdl_st = {
    .name_pc = "LIS2MDL", .address_u8 = 0x1E, .power_up_ms_u16 = 20,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x40, 0x4F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(5, 0x60, 0x20), SENSOR_WRITE(0x62, 0x10), SENSOR_WRITE(0x60, 0x8C)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x67), SENSOR_READ(8, 0x68)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x60, 0x03)),
    },
    .data_size_u16 = 8,
    SENSOR_CHANNELS(MAGNETIC_FIELD, {"temperature", "degC"}), .decode = lis2mdl_decode,
};

const sensor_chip_tst sensor_lsm303agr_magnetic_st = {
    .name_pc = "LSM303AGR magnetometer", .address_u8 = 0x1E, .power_up_ms_u16 = 20,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x40, 0x4F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x62, 0x10), SENSOR_WRITE(0x60, 0x8C)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x67), SENSOR_READ(6, 0x68)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x60, 0x03)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS(MAGNETIC_FIELD), .decode = lsm303agr_magnetic_decode,
};

/* LSM303DLHC, magnetometer: +-1.9 G, 855 LSB/G in X and Y, 760 in Z, 75 Hz; the data come in the order X, Z, Y, high
   byte first. An axis that is out of range reads -4096. */

static bool lsm303dlhc_magnetic_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    int16_t x = be16s(d), z = be16s(d + 2), y = be16s(d + 4);
    if (x == -4096 || y == -4096 || z == -4096) return false;
    v[0] = (float)x * (100.0f / 855.0f);
    v[1] = (float)y * (100.0f / 855.0f);
    v[2] = (float)z * (100.0f / 760.0f);
    return true;
}

const sensor_chip_tst sensor_lsm303dlhc_magnetic_st = {
    .name_pc = "LSM303DLHC magnetometer", .address_u8 = 0x1E, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x48, 0x0A), SENSOR_ID(0x34, 0x0B), SENSOR_ID(0x33, 0x0C)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x18), SENSOR_WRITE(0x01, 0x40), SENSOR_WRITE(0x02, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x01, 0x01, 0x09), SENSOR_READ(6, 0x03)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x02, 0x03)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS(MAGNETIC_FIELD), .decode = lsm303dlhc_magnetic_decode,
};
