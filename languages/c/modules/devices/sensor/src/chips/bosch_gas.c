/*
 * Bosch Sensortec BME680 and BME688: temperature, pressure, humidity and the resistance of the gas layer, with the
 * compensation of the data sheet in floating point.
 * Calibration: 23 bytes from 0x8A, 14 from 0xE1, 5 from 0x00. Data: 8 bytes from 0x1F, then the gas value and its range.
 * The heater gets 0x70, about 310 degC with a typical calibration: the steps of a job are constant, so they cannot use the
 * res_heat values of the part. Gas resistance 0: the heater was not stable or the value not valid.
 */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool bme68x_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    const uint8_t *h = c + 23;
    uint32_t raw_p = be24(d) >> 4, raw_t = be24(d + 3) >> 4;

    if (raw_t == 0x80000 || raw_p == 0x80000 || le16(c + 4) == 0) return false;

    float above = raw_t / 16384.0f - le16(h + 8) / 1024.0f;
    float fine = above * le16s(c) + above * above / 64.0f * ((int8_t)c[2] * 16.0f);
    float t = fine / 5120.0f;

    float x = fine / 2.0f - 64000.0f;
    float offset = (x * x * ((int8_t)c[15] / 131072.0f) + x * le16s(c + 12) * 2.0f) / 4.0f + le16s(c + 10) * 65536.0f;
    float slope = ((int8_t)c[8] * x * x / 16384.0f + le16s(c + 6) * x) / 524288.0f;
    slope = (1.0f + slope / 32768.0f) * le16(c + 4);
    float p = (1048576.0f - raw_p - offset / 4096.0f) * 6250.0f / slope, k = p / 256.0f;
    p += (le16s(c + 20) * p * p / 2147483648.0f + p * le16s(c + 18) / 32768.0f + k * k * k * (c[22] / 131072.0f) +
          (int8_t)c[14] * 128.0f) / 16.0f;

    uint16_t h1 = (uint16_t)(h[2] << 4 | (h[1] & 0x0F)), h2 = (uint16_t)(h[0] << 4 | h[1] >> 4);
    float r = be16(d + 6) - (h1 * 16.0f + (int8_t)h[3] / 2.0f * t);
    r *= h2 / 262144.0f * (1.0f + (int8_t)h[4] / 16384.0f * t + (int8_t)h[5] / 1048576.0f * t * t);
    r += (h[6] / 16384.0f + (int8_t)h[7] / 2097152.0f * t) * r * r;

    v[0] = t;
    v[1] = p / 100.0f;
    v[2] = r < 0.0f ? 0.0f : r > 100.0f ? 100.0f : r;
    return true;
}

static bool bme680_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    /* What the data sheet gives for the 16 ranges. */
    static const float factor[16] = {1, 1, 1, 1, 1, 0.99f, 1, 0.992f, 1, 1, 0.998f, 0.995f, 1, 0.99f, 1, 1};
    static const float scale[16] = {8000000.0f, 4000000.0f, 2000000.0f, 1000000.0f, 499500.4995f, 248262.1648f, 125000.0f, 63004.03226f,
                                    31281.28128f, 15625.0f, 7812.5f, 3906.25f, 1953.125f, 976.5625f, 488.28125f, 244.140625f};
    uint8_t range = d[9] & 0x0F;
    int32_t adc = be16(d + 8) >> 6;
    float   k = (1340.0f + 5.0f * extend(c[41] >> 4, 4)) * factor[range];

    v[3] = (d[9] & 0x30) == 0x30 ? k * scale[range] / (adc - 512 + k) : 0.0f;
    return bme68x_decode(c, d, v);
}

static bool bme688_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    int32_t adc = be16(d + 8) >> 6;

    v[3] = (d[9] & 0x30) == 0x30 ? 1000000.0f * (float)(262144UL >> (d[9] & 0x0F)) / (float)(4096 + 3 * (adc - 512)) : 0.0f;
    return bme68x_decode(c, d, v);
}

/* Humidity x1, temperature x2, pressure x4; the heater on for 100 ms. */
#define BME68X_JOBS(VARIANT, RUN_GAS, GAS) {                                                                                    \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x61, 0xD0), SENSOR_ID(VARIANT, 0xF0)),                                     \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0xE0, 0xB6), SENSOR_READ_CAL(23, 0x8A), SENSOR_READ_CAL(14, 0xE1), \
                                          SENSOR_READ_CAL(5, 0x00), SENSOR_WRITE(0x72, 0x01), SENSOR_WRITE(0x64, 0x59),         \
                                          SENSOR_WRITE(0x5A, 0x70), SENSOR_WRITE(0x71, RUN_GAS)),                               \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(115, 0x74, 0x4D), SENSOR_POLL(100, 0xE0, 0x80, 0x1D),               \
                                          SENSOR_READ(8, 0x1F), SENSOR_READ(2, GAS)),                                           \
    }

const sensor_chip_tst sensor_bme680_st = {
    .name_pc = "BME680", .address_u8 = 0x77, .power_up_ms_u16 = 2, .job_ast = BME68X_JOBS(0x00, 0x10, 0x2A),
    .cal_size_u16 = 42, .data_size_u16 = 10,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}, {"humidity", "%"}, {"gas_resistance", "Ohm"}), .decode = bme680_decode,
};

const sensor_chip_tst sensor_bme688_st = {
    .name_pc = "BME688", .address_u8 = 0x77, .power_up_ms_u16 = 2, .job_ast = BME68X_JOBS(0x01, 0x20, 0x2C),
    .cal_size_u16 = 42, .data_size_u16 = 10,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}, {"humidity", "%"}, {"gas_resistance", "Ohm"}), .decode = bme688_decode,
};
