/* Accelerometers of Analog Devices, MEMSensing and NXP, with NXP's magnetometer and gyroscope. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define ACCELERATION    {"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}

/* ADXL345 and ADXL343: +-16 g in full resolution, 256 LSB/g. ADXL375: +-200 g, 49 mg/LSB, whose DATA_FORMAT has to be
   0x0B. All at 100 Hz, low byte first; the identity is the same. */

static bool adxl345_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) / 256.0f;
    return true;
}

static bool adxl375_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) * 0.049f;
    return true;
}

#define ADXL34X_JOBS \
    { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xE5, 0x00)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x31, 0x0B), SENSOR_WRITE(0x2C, 0x0A), SENSOR_WRITE(0x2D, 0x08)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x80, 0x80, 0x30), SENSOR_READ(6, 0x32)), \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x2D, 0x00)), \
    }

const sensor_chip_tst sensor_adxl345_st = {
    .name_pc = "ADXL345", .address_u8 = 0x53, .power_up_ms_u16 = 5, .job_ast = ADXL34X_JOBS, .data_size_u16 = 6,
    SENSOR_CHANNELS(ACCELERATION), .decode = adxl345_decode,
};

const sensor_chip_tst sensor_adxl343_st = {
    .name_pc = "ADXL343", .address_u8 = 0x53, .power_up_ms_u16 = 5, .job_ast = ADXL34X_JOBS, .data_size_u16 = 6,
    SENSOR_CHANNELS(ACCELERATION), .decode = adxl345_decode,
};

const sensor_chip_tst sensor_adxl375_st = {
    .name_pc = "ADXL375", .address_u8 = 0x53, .power_up_ms_u16 = 5, .job_ast = ADXL34X_JOBS, .data_size_u16 = 6,
    SENSOR_CHANNELS(ACCELERATION), .decode = adxl375_decode,
};

/* MSA301 and MSA311: +-4 g, 125 Hz, left-justified, so 2^13 LSB/g in 16 bits whatever the resolution is. There is no
   documented status to poll without an interrupt; the first data need a period after power-on. */

static bool msa301_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) / 8192.0f;
    return true;
}

#define MSA301_JOBS \
    { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x13, 0x01)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x0F, 0x01), SENSOR_WRITE(0x10, 0x07), SENSOR_WRITE_WAIT(20, 0x11, 0x0A)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(6, 0x02)), \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x11, 0xC0)), \
    }

const sensor_chip_tst sensor_msa301_st = {
    .name_pc = "MSA301", .address_u8 = 0x26, .power_up_ms_u16 = 5, .job_ast = MSA301_JOBS, .data_size_u16 = 6,
    SENSOR_CHANNELS(ACCELERATION), .decode = msa301_decode,
};

const sensor_chip_tst sensor_msa311_st = {
    .name_pc = "MSA311", .address_u8 = 0x62, .power_up_ms_u16 = 5, .job_ast = MSA301_JOBS, .data_size_u16 = 6,
    SENSOR_CHANNELS(ACCELERATION), .decode = msa301_decode,
};

/* MMA8451: +-4 g, 14 bits left-justified (2048 LSB/g), high byte first, 100 Hz, high resolution. The reset is not
   acknowledged by every part, so the chip is only put into standby before it is set up. */

static bool mma8451_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)(be16s(d + 2 * i) >> 2) / 2048.0f;
    return true;
}

const sensor_chip_tst sensor_mma8451_st = {
    .name_pc = "MMA8451", .address_u8 = 0x1D, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x1A, 0x0D)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x2A, 0x00), SENSOR_WRITE(0x0E, 0x01), SENSOR_WRITE(0x2B, 0x02),
                                          SENSOR_WRITE(0x2A, 0x1D)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x00), SENSOR_READ(6, 0x01)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x2A, 0x00)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS(ACCELERATION), .decode = mma8451_decode,
};

/* FXOS8700: both sensors at 100 Hz (the accelerometer's 200 Hz setting), +-4 g, 0.1 uT/LSB. The magnetic data follow the
   acceleration in one read. The thermometer is uncalibrated and not read. */

static bool fxos8700_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) {
        v[i] = (float)(be16s(d + 2 * i) >> 2) / 2048.0f;
        v[3 + i] = (float)be16s(d + 6 + 2 * i) * 0.1f;
    }
    return true;
}

const sensor_chip_tst sensor_fxos8700_st = {
    .name_pc = "FXOS8700", .address_u8 = 0x1F, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xC7, 0x0D)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x2A, 0x00), SENSOR_WRITE(0x0E, 0x01), SENSOR_WRITE(0x2B, 0x02),
                                          SENSOR_WRITE(0x5B, 0x1F), SENSOR_WRITE(0x5C, 0x20), SENSOR_WRITE(0x2A, 0x15)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x08, 0x08, 0x00), SENSOR_READ(12, 0x01)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x2A, 0x00)),
    },
    .data_size_u16 = 12,
    SENSOR_CHANNELS(ACCELERATION, {"magnetic_field_x", "uT"}, {"magnetic_field_y", "uT"}, {"magnetic_field_z", "uT"}),
    .decode = fxos8700_decode,
};

/* FXAS21002C: +-500 deg/s, 15.625 mdps/LSB, high byte first, 100 Hz; 60 ms from standby to the first data. */

static bool fxas21002_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)be16s(d + 2 * i) * 0.015625f;
    v[3] = (float)(int8_t)d[6];
    return true;
}

const sensor_chip_tst sensor_fxas21002_st = {
    .name_pc = "FXAS21002C", .address_u8 = 0x21, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xD7, 0x0C)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x13, 0x00), SENSOR_WRITE(0x0D, 0x02), SENSOR_WRITE(0x13, 0x0E)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(150, 0x08, 0x08, 0x00), SENSOR_READ(6, 0x01), SENSOR_READ(1, 0x12)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x13, 0x00)),
    },
    .data_size_u16 = 7,
    SENSOR_CHANNELS({"angular_rate_x", "deg/s"}, {"angular_rate_y", "deg/s"}, {"angular_rate_z", "deg/s"}, {"temperature", "degC"}),
    .decode = fxas21002_decode,
};
