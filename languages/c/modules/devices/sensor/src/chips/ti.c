/* Texas Instruments: OPT4048 tristimulus colour sensor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * OPT4048: automatic range, 100 ms per channel, continuous. Each channel's CRC is checked as in the sheet's figure;
 * lux = channel 1 x 2.15e-3, CIE x and y from the sheet's matrix.
 */

static uint32_t opt4048_parity(uint32_t value)
{
    uint32_t p = 0;
    while (value) {
        p ^= value & 1u;
        value >>= 1;
    }
    return p;
}

static bool opt4048_channel(const uint8_t *d, float *codes)
{
    uint32_t exponent = d[0] >> 4, counter = d[3] >> 4;
    uint32_t mantissa = (uint32_t)(d[0] & 0x0F) << 16 | (uint32_t)d[1] << 8 | d[2];
    uint32_t crc = opt4048_parity(exponent) ^ opt4048_parity(mantissa) ^ opt4048_parity(counter);
    crc |= (opt4048_parity(counter & 0xA) ^ opt4048_parity(mantissa & 0xAAAAA) ^ opt4048_parity(exponent & 0xA)) << 1;
    crc |= (opt4048_parity(counter & 0x8) ^ opt4048_parity(mantissa & 0x88888) ^ opt4048_parity(exponent & 0x8)) << 2;
    crc |= opt4048_parity(mantissa & 0x80808) << 3;
    if (crc != (d[3] & 0x0Fu)) return false;
    *codes = (float)mantissa * (float)(1u << exponent);
    return true;
}

static bool opt4048_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    static const float m[3][3] = {
        {2.34892992e-4f, -1.89652390e-5f, 1.20811684e-5f},
        {4.07467441e-5f, 1.98958202e-4f, -1.58848115e-5f},
        {9.28619404e-5f, -1.69739553e-5f, 6.74021520e-4f},
    };
    float ch[3], xyz[3] = {0.0f, 0.0f, 0.0f};
    (void)cal;
    for (int i = 0; i < 3; i++) {
        if (!opt4048_channel(d + 4 * i, &ch[i])) return false;
    }
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) xyz[j] += ch[i] * m[i][j];
    }
    float sum = xyz[0] + xyz[1] + xyz[2];
    v[0] = ch[1] * 2.15e-3f;
    v[1] = sum > 0.0f ? xyz[0] / sum : 0.0f;
    v[2] = sum > 0.0f ? xyz[1] / sum : 0.0f;
    return true;
}

const sensor_chip_tst sensor_opt4048_st = {
    .name_pc = "OPT4048", .address_u8 = 0x44, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x11), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0xFF, .value_u8 = 0x21}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x0B, 0x80, 0x11), SENSOR_WRITE_WAIT(450, 0x0A, 0x32, 0x38)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(12, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x0A, 0x32, 0x08)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(450, 0x0A, 0x32, 0x38)),
    },
    .data_size_u16 = 12,
    SENSOR_CHANNELS({"illuminance", "lx"}, {"chromaticity_x", ""}, {"chromaticity_y", ""}), .decode = opt4048_decode,
};
