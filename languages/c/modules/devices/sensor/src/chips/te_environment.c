/* TE Connectivity (MEAS): HTU21D, HTU31D, MS8607; and the Si7021, which has the HTU21D's commands. CRC-8 0x31 from 0. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* HTU21D: humidity and temperature are two measurements, at most 16 and 50 ms. Bit 1 of a result tells which one it is. */

static bool htu21d_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (sensor_crc8(d, 2, 0x31, 0x00) != d[2] || sensor_crc8(d + 3, 2, 0x31, 0x00) != d[5]) return false;
    if ((d[1] & 0x02) != 0 || (d[4] & 0x02) == 0) return false;
    float humidity = -6.0f + 125.0f * (be16(d + 3) & 0xFFFC) / 65536.0f;
    v[0] = -46.85f + 175.72f * (be16(d) & 0xFFFC) / 65536.0f;
    v[1] = humidity < 0.0f ? 0.0f : humidity > 100.0f ? 100.0f : humidity;
    return true;
}

const sensor_chip_tst sensor_htu21d_st = {
    .name_pc = "HTU21D", .address_u8 = 0x40, .power_up_ms_u16 = 15,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(15, 0xFE), SENSOR_ID(0x02, 0xE7)),     /* reset; the user register's default */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(51, 0xF3), SENSOR_READ_ONLY(3), SENSOR_WRITE_WAIT(17, 0xF5), SENSOR_READ_ONLY(3)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = htu21d_decode,
};

/* Si7021: measuring the humidity (12 ms) measures the temperature as well (10.8 ms), E0 reads that without a checksum. */

static bool si7021_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (sensor_crc8(d, 2, 0x31, 0x00) != d[2]) return false;
    float humidity = -6.0f + 125.0f * be16(d) / 65536.0f;
    v[0] = -46.85f + 175.72f * be16(d + 3) / 65536.0f;
    v[1] = humidity < 0.0f ? 0.0f : humidity > 100.0f ? 100.0f : humidity;
    return true;
}

const sensor_chip_tst sensor_si7021_st = {
    .name_pc = "SI7021", .address_u8 = 0x40, .power_up_ms_u16 = 80,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(15, 0xFE), SENSOR_ID(0x15, 0xFC, 0xC9)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(24, 0xF5), SENSOR_READ_ONLY(3), SENSOR_READ(2, 0xE0)),
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = si7021_decode,
};

/* HTU31D: both at the highest resolution in 25 ms. No identity: the diagnostic byte has to be without a memory error and
   with the heater off. */

static bool htu31_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (sensor_crc8(d, 2, 0x31, 0x00) != d[2] || sensor_crc8(d + 3, 2, 0x31, 0x00) != d[5]) return false;
    v[0] = -40.0f + 165.0f * be16(d) / 65535.0f;
    v[1] = 100.0f * be16(d + 3) / 65535.0f;
    return true;
}

const sensor_chip_tst sensor_htu31_st = {
    .name_pc = "HTU31", .address_u8 = 0x40, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(15, 0x1E), {SENSOR_TX(0x08), .rx_len_u16 = 2, .mask_u8 = 0x81, .value_u8 = 0x00}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(26, 0x5E), SENSOR_READ(6, 0x00)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = htu31_decode,
};

/* MS8607, pressure and temperature: calibration words with a CRC-4, then two conversions of at most 17.2 ms and the
   compensation of the second order. */

static bool ms8607_prom_ok(const uint8_t *cal)
{
    uint16_t rest = 0;
    for (uint8_t i = 0; i < 16; i++) {
        rest ^= i == 0 ? cal[0] & 0x0F : i < 14 ? cal[i] : 0;
        for (uint8_t bit = 0; bit < 8; bit++) rest = (uint16_t)(rest & 0x8000 ? rest << 1 ^ 0x3000 : rest << 1);
    }
    return rest >> 12 == cal[0] >> 4;
}

static bool ms8607_pt_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    int32_t d1 = (int32_t)be24(d), d2 = (int32_t)be24(d + 3);
    if (d1 == 0 || d2 == 0 || !ms8607_prom_ok(cal)) return false;

    int32_t dt = d2 - ((int32_t)be16(cal + 10) << 8);
    int32_t temp = 2000 + (int32_t)(((int64_t)dt * be16(cal + 12)) >> 23);                  /* 0.01 degrees */
    int64_t offset = ((int64_t)be16(cal + 4) << 17) + (((int64_t)be16(cal + 8) * dt) >> 6);
    int64_t sensitivity = ((int64_t)be16(cal + 2) << 16) + (((int64_t)be16(cal + 6) * dt) >> 7);
    int64_t square = (int64_t)dt * dt;
    if (temp < 2000) {
        int64_t below = (int64_t)(temp - 2000) * (temp - 2000);
        offset -= (61 * below) >> 4;
        sensitivity -= (29 * below) >> 4;
        if (temp < -1500) {
            below = (int64_t)(temp + 1500) * (temp + 1500);
            offset -= 17 * below;
            sensitivity -= 9 * below;
        }
        temp -= (int32_t)((3 * square) >> 33);
    } else {
        temp -= (int32_t)((5 * square) >> 38);
    }
    int32_t pressure = (int32_t)((((d1 * sensitivity) >> 21) - offset) >> 15);              /* Pa */
    v[0] = pressure * 0.01f;
    v[1] = temp * 0.01f;
    return true;
}

const sensor_chip_tst sensor_ms8607_pt_st = {
    .name_pc = "MS8607 PT", .address_u8 = 0x76, .power_up_ms_u16 = 15,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(15, 0x1E)),                                 /* reset loads the calibration */
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_READ_CAL(2, 0xA0), SENSOR_READ_CAL(2, 0xA2), SENSOR_READ_CAL(2, 0xA4), SENSOR_READ_CAL(2, 0xA6),
                                          SENSOR_READ_CAL(2, 0xA8), SENSOR_READ_CAL(2, 0xAA), SENSOR_READ_CAL(2, 0xAC)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(18, 0x4A), SENSOR_READ(3, 0x00), SENSOR_WRITE_WAIT(18, 0x5A), SENSOR_READ(3, 0x00)),
    },
    .cal_size_u16 = 14, .data_size_u16 = 6, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = ms8607_pt_decode,
};

/* MS8607, humidity: a second chip in the package. For the best accuracy the application adds
   (20 degrees - temperature) * -0.18 % with the temperature of the other one. */

static bool ms8607_rh_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (sensor_crc8(d, 2, 0x31, 0x00) != d[2]) return false;
    float humidity = -6.0f + 125.0f * (be16(d) & 0xFFFC) / 65536.0f;
    v[0] = humidity < 0.0f ? 0.0f : humidity > 100.0f ? 100.0f : humidity;
    return true;
}

const sensor_chip_tst sensor_ms8607_rh_st = {
    .name_pc = "MS8607 RH", .address_u8 = 0x40, .power_up_ms_u16 = 15,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(15, 0xFE), {SENSOR_TX(0xE7), .rx_len_u16 = 1, .mask_u8 = 0x85, .value_u8 = 0x00}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(17, 0xF5), SENSOR_READ_ONLY(3)),
    },
    .data_size_u16 = 3, SENSOR_CHANNELS({"humidity", "%"}), .decode = ms8607_rh_decode,
};
