/* Bosch Sensortec. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* BME280: the compensation of the data sheet in floating point. Calibration: 0x88-0xA1, then 0xE1-0xE7. */

static float bmx280_temperature(const uint8_t *c, const uint8_t *d, float *fine)
{
    int32_t adc = (int32_t)(be24(d) >> 4);
    float   a = (adc / 16384.0f - le16(c) / 1024.0f) * le16s(c + 2);
    float   b = adc / 131072.0f - le16(c) / 8192.0f;

    *fine = a + b * b * le16s(c + 4);
    return *fine / 5120.0f;
}

static float bmx280_pressure(const uint8_t *c, const uint8_t *d, float fine)
{
    float a = fine / 2.0f - 64000.0f;
    float b = a * a * le16s(c + 16) / 32768.0f + a * le16s(c + 14) * 2.0f;

    b = b / 4.0f + le16s(c + 12) * 65536.0f;
    a = (le16s(c + 10) * a * a / 524288.0f + le16s(c + 8) * a) / 524288.0f;
    a = (1.0f + a / 32768.0f) * le16(c + 6);
    if (a == 0.0f) return 0.0f;

    float p = (1048576.0f - (float)(be24(d) >> 4) - b / 4096.0f) * 6250.0f / a;
    a = le16s(c + 22) * p * p / 2147483648.0f;
    b = p * le16s(c + 20) / 32768.0f;
    return (p + (a + b + le16s(c + 18)) / 16.0f) / 100.0f;
}

static bool bme280_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    const uint8_t *h = c + 26;
    float   fine;

    v[0] = bmx280_temperature(c, d + 3, &fine);
    v[1] = bmx280_pressure(c, d, fine);

    int32_t h4 = extend((uint32_t)h[3] << 4 | (h[4] & 0x0F), 12), h5 = extend((uint32_t)h[5] << 4 | h[4] >> 4, 12);
    float   x = fine - 76800.0f;
    x = (be16(d + 6) - (h4 * 64.0f + h5 / 16384.0f * x)) *
        (le16s(h) / 65536.0f * (1.0f + (int8_t)h[6] / 67108864.0f * x * (1.0f + h[2] / 67108864.0f * x)));
    x *= 1.0f - c[25] * x / 524288.0f;
    v[2] = x < 0.0f ? 0.0f : x > 100.0f ? 100.0f : x;
    return be24(d) >> 4 != 0x80000;
}

const sensor_chip_tst sensor_bme280_st = {
    .name_pc = "BME280", .address_u8 = 0x76, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x60, 0xD0)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0xE0, 0xB6), SENSOR_READ_CAL(26, 0x88), SENSOR_READ_CAL(7, 0xE1),
                                          SENSOR_WRITE(0xF2, 0x01)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0xF4, 0x25), SENSOR_POLL(50, 0x08, 0x00, 0xF3), SENSOR_READ(8, 0xF7)),
    },
    .cal_size_u16 = 33, .data_size_u16 = 8,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}, {"humidity", "%"}), .decode = bme280_decode,
};
