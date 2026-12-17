/* Pressure sensors of Infineon, Goertek, NXP and Honeywell. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * DPS310 and SPA06-003. Coefficients from 0x10: c0 and c1 of 12 bits, c00 and c10 of 20, c01 c11 c20 c21 c30 of 16; the
 * SPA06 adds c31 and c40 of 12. Temperature once (3.6 ms), pressure 16 times (27.6 ms): factors 524288 and 253952.
 */

static bool dps310_values(const uint8_t *c, const uint8_t *d, float *v, float c31, float c40)
{
    float t = (float)extend(be24(d), 24) / 524288.0f, p = (float)extend(be24(d + 3), 24) / 253952.0f;
    float c0 = (float)extend((uint32_t)c[0] << 4 | c[1] >> 4, 12), c1 = (float)extend((uint32_t)c[1] << 8 | c[2], 12);
    float c00 = (float)extend(be24(c + 3) >> 4, 20), c10 = (float)extend(be24(c + 5), 20);

    v[0] = c0 / 2.0f + c1 * t;
    v[1] = (c00 + p * (c10 + p * (be16s(c + 12) + p * (be16s(c + 16) + p * c40))) +
            t * (be16s(c + 8) + p * (be16s(c + 10) + p * (be16s(c + 14) + p * c31)))) / 100.0f;
    return true;
}

static bool dps310_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    return dps310_values(c, d, v, 0.0f, 0.0f);
}

static bool spa06_003_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    return dps310_values(c, d, v, (float)extend(be16(c + 18) >> 4, 12), (float)extend(be16(c + 19), 12));
}

/* Coefficients and sensor ready; P 16 times, T once, with the sensor the coefficients are for; the shift for P. */
#define DPS310_JOBS(ID, COEFFICIENTS) {                                                                                         \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(ID, 0x0D)),                                                                 \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_POLL(100, 0xC0, 0xC0, 0x08), SENSOR_READ_CAL(COEFFICIENTS, 0x10),              \
                                          SENSOR_WRITE(0x06, 0x04), SENSOR_WRITE(0x07, 0x80), SENSOR_WRITE(0x09, 0x04)),        \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(4, 0x08, 0x02), SENSOR_POLL(50, 0x20, 0x20, 0x08), SENSOR_READ(3, 0x03), \
                                          SENSOR_WRITE_WAIT(28, 0x08, 0x01), SENSOR_POLL(50, 0x10, 0x10, 0x08), SENSOR_READ(3, 0x00)), \
    }

const sensor_chip_tst sensor_dps310_st = {
    .name_pc = "DPS310", .address_u8 = 0x77, .power_up_ms_u16 = 40, .job_ast = DPS310_JOBS(0x10, 18),
    .cal_size_u16 = 18, .data_size_u16 = 6,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = dps310_decode,
};

const sensor_chip_tst sensor_spa06_003_st = {
    .name_pc = "SPA06-003", .address_u8 = 0x77, .power_up_ms_u16 = 40, .job_ast = DPS310_JOBS(0x11, 21),
    .cal_size_u16 = 21, .data_size_u16 = 6,
    SENSOR_CHANNELS({"temperature", "degC"}, {"pressure", "hPa"}), .decode = spa06_003_decode,
};

/* MPL115A2: 10-bit values and a0 b1 b2 c12. The chip has no identity; the temperature is a rough one. */

static bool mpl115a2_decode(const uint8_t *c, const uint8_t *d, float *v)
{
    float p = be16(d) >> 6, t = be16(d + 2) >> 6;
    float compensated = be16s(c) / 8.0f + (be16s(c + 2) / 8192.0f + be16s(c + 6) / 16777216.0f * t) * p + be16s(c + 4) / 16384.0f * t;

    v[0] = (compensated * 65.0f / 1023.0f + 50.0f) * 10.0f;
    v[1] = 25.0f - (t - 472.0f) / 5.35f;
    return be16(c) != 0 && be16(c) != 0xFFFF;
}

const sensor_chip_tst sensor_mpl115a2_st = {
    .name_pc = "MPL115A2", .address_u8 = 0x60, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_READ_CAL(8, 0x04)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(5, 0x12, 0x00), SENSOR_READ(4, 0x00)),
    },
    .cal_size_u16 = 8, .data_size_u16 = 4,
    SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = mpl115a2_decode,
};

/* MPL3115A2 as a barometer: 1/64 Pa with the lowest bits unused, 1/256 degC. One shot, 16 times oversampling: 66 ms. */

static bool mpl3115a2_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)be24(d) / 6400.0f;
    v[1] = be16s(d + 3) / 256.0f;
    return true;
}

const sensor_chip_tst sensor_mpl3115a2_st = {
    .name_pc = "MPL3115A2", .address_u8 = 0x60, .power_up_ms_u16 = 60,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xC4, 0x0C)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x26, 0x20), SENSOR_WRITE(0x13, 0x07)),          /* standby; data flags on */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(66, 0x26, 0x22), SENSOR_POLL(100, 0x06, 0x06, 0x06), SENSOR_READ(5, 0x01)),
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = mpl3115a2_decode,
};

/* MPRLS0025PA, 0 to 25 psi over 10 % to 90 % of 2^24. Status: 0x40 powered, 0x20 busy, 0x04 memory wrong, 0x01 saturated. */

static bool mprls_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if ((d[0] & 0x65) != 0x40) return false;
    v[0] = ((float)be24(d + 1) - 1677721.6f) * (25.0f * 68.947573f / 13421772.8f);
    return true;
}

const sensor_chip_tst sensor_mprls_st = {
    .name_pc = "MPRLS", .address_u8 = 0x18, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({.rx_len_u16 = 1, .mask_u8 = 0x65, .value_u8 = 0x40}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(6, 0xAA, 0x00, 0x00), SENSOR_READ_ONLY(4)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"pressure", "hPa"}), .decode = mprls_decode,
};
