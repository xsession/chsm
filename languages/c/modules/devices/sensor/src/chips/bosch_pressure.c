/* Bosch Sensortec pressure sensors. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * BMP085 and BMP180: the algorithm of the data sheet in floating point. Calibration 0xAA-0xBF: AC1 AC2 AC3 AC4 AC5 AC6 B1
 * B2 MB MC MD. Temperature at most 4.5 ms, pressure with eightfold oversampling at most 25.5 ms.
 */

static bool bmp180_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    for (uint8_t i = 0; i < 22; i += 2)
        if (be16(c + i) == 0 || be16(c + i) == 0xFFFF) return false;

    float heat = (float)(be16(d) - be16(c + 10)) * be16(c + 8) / 32768.0f;
    if (heat + be16s(c + 20) == 0.0f) return false;
    heat += be16s(c + 18) * 2048.0f / (heat + be16s(c + 20));
    v[0] = (heat + 8.0f) / 160.0f;

    float over = heat - 4000.0f, square = over * over / 4096.0f;
    float b3 = (be16s(c) * 4.0f + be16s(c + 14) * square / 2048.0f + be16s(c + 2) * over / 2048.0f) * 2.0f;
    float x3 = (be16s(c + 4) * over / 8192.0f + be16s(c + 12) * square / 65536.0f) / 4.0f;
    float b4 = be16(c + 6) * (x3 + 32768.0f) / 32768.0f;
    float p = ((float)(be24(d + 2) >> 5) - b3) * (50000.0f / 8.0f) * 2.0f / b4;
    float x1 = p / 256.0f;

    p += (x1 * x1 * 3038.0f / 65536.0f - 7357.0f * p / 65536.0f + 3791.0f) / 16.0f;
    v[1] = p / 100.0f;
    return true;
}

#define BMP180_JOBS {                                                                                                           \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x55, 0xD0)),                                                               \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_READ_CAL(22, 0xAA)),                                                           \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(5, 0xF4, 0x2E), SENSOR_READ(2, 0xF6),                               \
                                          SENSOR_WRITE_WAIT(26, 0xF4, 0xF4), SENSOR_READ(3, 0xF6)),                             \
    }

const sensor_chip_tst sensor_bmp085_st = {
    .name_pc = "BMP085", .address_u8 = 0x77, .power_up_ms_u16 = 10, .job_ast = BMP180_JOBS,
    .cal_size_u16 = 22, .data_size_u16 = 5,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = bmp180_decode,
};

const sensor_chip_tst sensor_bmp180_st = {
    .name_pc = "BMP180", .address_u8 = 0x77, .power_up_ms_u16 = 10, .job_ast = BMP180_JOBS,
    .cal_size_u16 = 22, .data_size_u16 = 5,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = bmp180_decode,
};

/* BMP280: calibration 0x88-0x9F, T1-T3 and P1-P9; the compensation of the data sheet in floating point. */

static bool bmp280_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    if (be24(d) >> 4 == 0x80000 || le16(c + 6) == 0) return false;

    float above = (float)(be24(d + 3) >> 4) / 16384.0f - le16(c) / 1024.0f;
    float fine = above * le16s(c + 2) + above * above / 64.0f * le16s(c + 4);
    v[0] = fine / 5120.0f;

    float x = fine / 2.0f - 64000.0f;
    float offset = (x * x * le16s(c + 16) / 32768.0f + x * le16s(c + 14) * 2.0f) / 4.0f + le16s(c + 12) * 65536.0f;
    float slope = (le16s(c + 10) * x * x / 524288.0f + le16s(c + 8) * x) / 524288.0f;
    slope = (1.0f + slope / 32768.0f) * le16(c + 6);
    float p = (1048576.0f - (float)(be24(d) >> 4) - offset / 4096.0f) * 6250.0f / slope;

    p += (le16s(c + 22) * p * p / 2147483648.0f + p * le16s(c + 20) / 32768.0f + le16s(c + 18)) / 16.0f;
    v[1] = p / 100.0f;
    return true;
}

const sensor_chip_tst sensor_bmp280_st = {
    .name_pc = "BMP280", .address_u8 = 0x76, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x58, 0xD0)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0xE0, 0xB6), SENSOR_READ_CAL(24, 0x88)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(7, 0xF4, 0x25), SENSOR_POLL(50, 0x08, 0x00, 0xF3), SENSOR_READ(6, 0xF7)),
    },
    .cal_size_u16 = 24, .data_size_u16 = 6,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = bmp280_decode,
};

/* BMP388 and BMP390: calibration 0x31-0x45 with Bosch's scales for floating point. Pressure x8, temperature x1: 21.5 ms. */

static bool bmp388_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    uint32_t raw_p = le24(d), raw_t = le24(d + 3);

    if (raw_p == 0x800000 || raw_t == 0x800000) return false;

    float above = (float)((int32_t)raw_t - (int32_t)le16(c) * 256);
    float t = above * (le16(c + 2) / 1073741824.0f + above * ((int8_t)c[4] / 281474976710656.0f));
    float p = (float)raw_p;
    float offset = le16(c + 11) * 8.0f + t * (le16(c + 13) / 64.0f + t * ((int8_t)c[15] / 256.0f + t * ((int8_t)c[16] / 32768.0f)));
    float slope = (le16s(c + 5) - 16384) / 1048576.0f +
                  t * ((le16s(c + 7) - 16384) / 536870912.0f +
                       t * ((int8_t)c[9] / 4294967296.0f + t * ((int8_t)c[10] / 137438953472.0f)));
    float bend = le16s(c + 17) / 281474976710656.0f + t * ((int8_t)c[19] / 281474976710656.0f) +
                 p * ((int8_t)c[20] / 36893488147419103232.0f);

    v[0] = t;
    v[1] = (offset + p * (slope + p * bend)) / 100.0f;
    return true;
}

#define BMP388_JOBS(ID) {                                                                                                       \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(ID, 0x00)),                                                                 \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0x7E, 0xB6), SENSOR_READ_CAL(21, 0x31), SENSOR_WRITE(0x1C, 0x03)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(18, 0x1B, 0x13), SENSOR_POLL(50, 0x60, 0x60, 0x03),                 \
                                          SENSOR_READ(6, 0x04)),                                                                \
    }

const sensor_chip_tst sensor_bmp388_st = {
    .name_pc = "BMP388", .address_u8 = 0x77, .power_up_ms_u16 = 2, .job_ast = BMP388_JOBS(0x50),
    .cal_size_u16 = 21, .data_size_u16 = 6,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = bmp388_decode,
};

const sensor_chip_tst sensor_bmp390_st = {
    .name_pc = "BMP390", .address_u8 = 0x77, .power_up_ms_u16 = 2, .job_ast = BMP388_JOBS(0x60),
    .cal_size_u16 = 21, .data_size_u16 = 6,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = bmp388_decode,
};

/* BMP580, BMP581, BMP585: compensated in the chip, 1/65536 degC and 1/64 Pa; 0x7F7F7F before the first measurement. */

static bool bmp581_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (le24(d) == 0x7F7F7F || le24(d + 3) == 0x7F7F7F) return false;
    v[0] = (float)extend(le24(d), 24) / 65536.0f;
    v[1] = (float)le24(d + 3) / 6400.0f;
    return true;
}

#define BMP581_JOBS(ID) {                                                                                                       \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(ID, 0x01)),                                                                 \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0x7E, 0xB6), SENSOR_POLL(20, 0x06, 0x02, 0x28),   /* memory ready */ \
                                          SENSOR_WRITE(0x15, 0x01), SENSOR_WRITE(0x36, 0x60)),                  /* data ready; P x16 */ \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x37, 0xF2), SENSOR_POLL(50, 0x01, 0x01, 0x27), /* forced mode */ \
                                          SENSOR_READ(6, 0x1D)),                                                                \
    }

const sensor_chip_tst sensor_bmp580_st = {
    .name_pc = "BMP580", .address_u8 = 0x47, .power_up_ms_u16 = 3, .job_ast = BMP581_JOBS(0x50),
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = bmp581_decode,
};

const sensor_chip_tst sensor_bmp581_st = {
    .name_pc = "BMP581", .address_u8 = 0x47, .power_up_ms_u16 = 3, .job_ast = BMP581_JOBS(0x50),
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = bmp581_decode,
};

const sensor_chip_tst sensor_bmp585_st = {
    .name_pc = "BMP585", .address_u8 = 0x47, .power_up_ms_u16 = 3, .job_ast = BMP581_JOBS(0x51),
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = bmp581_decode,
};
