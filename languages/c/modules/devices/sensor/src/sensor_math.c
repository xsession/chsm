#include "sensor_math.h"

uint8_t sensor_crc8(const uint8_t *data, uint16_t len, uint8_t polynomial, uint8_t start)
{
    uint8_t crc = start;

    while (len--)
    {
        crc ^= *data++;
        for (uint8_t bit = 0; bit < 8; bit++)
        {
            crc = crc & 0x80 ? (uint8_t)(crc << 1 ^ polynomial) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

bool sensor_words_ok(const uint8_t *data, uint8_t words)
{
    for (; words--; data += 3)
    {
        if (sensor_crc8(data, 2, 0x31, 0xFF) != data[2]) return false;
    }
    return true;
}

/* Small versions of the four functions a few formulas need, so that no C library has to be there. Relative error below 1e-6. */

float sensor_exp(float x)
{
    if (x < -87.0f) return 0.0f;
    if (x > 88.0f) x = 88.0f;

    int32_t n = (int32_t)(x * 1.44269504f + (x < 0 ? -0.5f : 0.5f));
    float   r = x - (float)n * 0.693359375f + (float)n * 2.12194440e-4f;
    float   y = 1.0f + r * (1.0f + r * (0.5f + r * (1.6666667e-1f + r * (4.1666667e-2f + r * (8.3333333e-3f + r * 1.3888889e-3f)))));
    union { float f; int32_t i; } scale = {.i = (n + 127) << 23};

    return y * scale.f;
}

float sensor_ln(float x)
{
    if (x <= 0.0f) return -87.0f;

    union { float f; int32_t i; } u = {.f = x};
    int32_t e = ((u.i >> 23) & 0xFF) - 127;

    u.i = (u.i & 0x7FFFFF) | 0x3F800000;
    if (u.f > 1.41421356f)
    {
        u.f *= 0.5f;
        e++;
    }
    float s = (u.f - 1.0f) / (u.f + 1.0f), z = s * s;
    return 2.0f * s * (1.0f + z * (0.33333333f + z * (0.2f + z * (0.14285714f + z * 0.11111111f)))) + (float)e * 0.69314718f;
}

float sensor_sqrt(float x)
{
    if (x <= 0.0f) return 0.0f;

    union { float f; int32_t i; } u = {.f = x};
    u.i = (u.i >> 1) + 0x1FBD1DF5;
    for (uint8_t i = 0; i < 4; i++) u.f = 0.5f * (u.f + x / u.f);
    return u.f;
}

float sensor_pow(float base, float exponent)
{
    return base <= 0.0f ? 0.0f : sensor_exp(exponent * sensor_ln(base));
}
