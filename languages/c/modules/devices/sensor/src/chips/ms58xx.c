/* TE Connectivity MS5837-30BA, MS5837-02BA and MS5803-14BA pressure sensors: reset, PROM words with a CRC-4, then D1 and D2
   with OSR 8192 (MS5803: 4096) and the data sheets' compensation of the second order (BlueRobotics MS5837 library, SparkFun
   MS5803-14BA library, TE data sheets). */
#include "sensor_chips.h"
#include "sensor_math.h"

/* CRC-4 over 8 words; `word` is cleared to `keep` first, the result is compared with the nibble at `shift` of that word. */
static bool ms58_crc_ok(const uint8_t *cal, uint8_t word, uint16_t keep, uint8_t shift)
{
    uint16_t rest = 0;
    for (uint8_t i = 0; i < 16; i++) {
        uint16_t w = i / 2 < 8 ? be16(cal + (i & 0xFE)) : 0;
        if (i / 2 == word) w &= keep;
        rest ^= (i & 1) ? (w & 0xFF) : (w >> 8);
        for (uint8_t bit = 0; bit < 8; bit++) rest = (uint16_t)(rest & 0x8000 ? rest << 1 ^ 0x3000 : rest << 1);
    }
    return (rest >> 12) == ((be16(cal + 2 * word) >> shift) & 0x0F);
}

static bool ms5837_30ba_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    uint8_t c[16] = {0};
    for (uint8_t i = 0; i < 14; i++) c[i] = cal[i];
    int32_t d1 = (int32_t)be24(d), d2 = (int32_t)be24(d + 3);
    if (d1 == 0 || d2 == 0 || !ms58_crc_ok(c, 0, 0x0FFF, 12)) return false;
    int32_t dt = d2 - ((int32_t)be16(cal + 10) << 8);
    int32_t temp = 2000 + (int32_t)(((int64_t)dt * be16(cal + 12)) >> 23);
    int64_t off = ((int64_t)be16(cal + 4) << 16) + (((int64_t)be16(cal + 8) * dt) >> 7);
    int64_t sens = ((int64_t)be16(cal + 2) << 15) + (((int64_t)be16(cal + 6) * dt) >> 8);
    int64_t ti, offi, sensi;
    if (temp < 2000) {
        int64_t below = (int64_t)(temp - 2000) * (temp - 2000);
        ti = (3 * (int64_t)dt * dt) >> 33;
        offi = (3 * below) / 2;
        sensi = (5 * below) / 8;
        if (temp < -1500) {
            int64_t cold = (int64_t)(temp + 1500) * (temp + 1500);
            offi += 7 * cold;
            sensi += 4 * cold;
        }
    } else {
        ti = (2 * (int64_t)dt * dt) >> 37;
        offi = ((int64_t)(temp - 2000) * (temp - 2000)) / 16;
        sensi = 0;
    }
    off -= offi;
    sens -= sensi;
    int32_t p = (int32_t)((((d1 * sens) >> 21) - off) >> 13);         /* 0.1 mbar */
    v[0] = p * 0.1f;
    v[1] = (temp - (int32_t)ti) * 0.01f;
    return true;
}

static bool ms5837_02ba_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    uint8_t c[16] = {0};
    for (uint8_t i = 0; i < 14; i++) c[i] = cal[i];
    int32_t d1 = (int32_t)be24(d), d2 = (int32_t)be24(d + 3);
    if (d1 == 0 || d2 == 0 || !ms58_crc_ok(c, 0, 0x0FFF, 12)) return false;
    int32_t dt = d2 - ((int32_t)be16(cal + 10) << 8);
    int32_t temp = 2000 + (int32_t)(((int64_t)dt * be16(cal + 12)) >> 23);
    int64_t off = ((int64_t)be16(cal + 4) << 17) + (((int64_t)be16(cal + 8) * dt) >> 6);
    int64_t sens = ((int64_t)be16(cal + 2) << 16) + (((int64_t)be16(cal + 6) * dt) >> 7);
    int64_t ti = 0;
    if (temp < 2000) {
        int64_t below = (int64_t)(temp - 2000) * (temp - 2000);
        ti = (11 * (int64_t)dt * dt) >> 35;
        off -= (31 * below) / 8;
        sens -= (63 * below) / 32;
    }
    int32_t p = (int32_t)((((d1 * sens) >> 21) - off) >> 15);         /* 0.01 mbar */
    v[0] = p * 0.01f;
    v[1] = (temp - (int32_t)ti) * 0.01f;
    return true;
}

static bool ms5803_14ba_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    int32_t d1 = (int32_t)be24(d), d2 = (int32_t)be24(d + 3);
    if (d1 == 0 || d2 == 0 || !ms58_crc_ok(cal, 7, 0xFF00, 0)) return false;
    int32_t dt = d2 - ((int32_t)be16(cal + 10) << 8);
    int32_t temp = 2000 + (int32_t)(((int64_t)dt * be16(cal + 12)) >> 23);
    int64_t off = ((int64_t)be16(cal + 4) << 16) + (((int64_t)be16(cal + 8) * dt) >> 7);
    int64_t sens = ((int64_t)be16(cal + 2) << 15) + (((int64_t)be16(cal + 6) * dt) >> 8);
    int64_t t2, off2, sens2 = 0;
    if (temp < 2000) {
        int64_t below = (int64_t)(temp - 2000) * (temp - 2000);
        t2 = (3 * (int64_t)dt * dt) >> 33;
        off2 = (3 * below) / 2;
        sens2 = (5 * below) / 8;
        if (temp < -1500) {
            int64_t cold = (int64_t)(temp + 1500) * (temp + 1500);
            off2 += 7 * cold;
            sens2 += 4 * cold;
        }
    } else {
        t2 = (7 * (int64_t)dt * dt) >> 37;
        off2 = ((int64_t)(temp - 2000) * (temp - 2000)) / 16;
    }
    off -= off2;
    sens -= sens2;
    int32_t p = (int32_t)((((d1 * sens) >> 21) - off) >> 15);         /* 0.1 mbar */
    v[0] = p * 0.1f;
    v[1] = (temp - (int32_t)t2) * 0.01f;
    return true;
}

#define MS58_PROM7 SENSOR_READ_CAL(2, 0xA0), SENSOR_READ_CAL(2, 0xA2), SENSOR_READ_CAL(2, 0xA4), SENSOR_READ_CAL(2, 0xA6), \
                   SENSOR_READ_CAL(2, 0xA8), SENSOR_READ_CAL(2, 0xAA), SENSOR_READ_CAL(2, 0xAC)

const sensor_chip_tst sensor_ms5837_30ba_st = {
    .name_pc = "MS5837_30BA", .address_u8 = 0x76, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x1E)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(MS58_PROM7),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(19, 0x4A), SENSOR_READ(3, 0x00), SENSOR_WRITE_WAIT(19, 0x5A), SENSOR_READ(3, 0x00)),
    },
    .cal_size_u16 = 14, .data_size_u16 = 6, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = ms5837_30ba_decode,
};

const sensor_chip_tst sensor_ms5837_02ba_st = {
    .name_pc = "MS5837_02BA", .address_u8 = 0x76, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x1E)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(MS58_PROM7),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(18, 0x4A), SENSOR_READ(3, 0x00), SENSOR_WRITE_WAIT(18, 0x5A), SENSOR_READ(3, 0x00)),
    },
    .cal_size_u16 = 14, .data_size_u16 = 6, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = ms5837_02ba_decode,
};

const sensor_chip_tst sensor_ms5803_14ba_st = {
    .name_pc = "MS5803_14BA", .address_u8 = 0x76, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0x1E)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(MS58_PROM7, SENSOR_READ_CAL(2, 0xAE)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x48), SENSOR_READ(3, 0x00), SENSOR_WRITE_WAIT(10, 0x58), SENSOR_READ(3, 0x00)),
    },
    .cal_size_u16 = 16, .data_size_u16 = 6, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = ms5803_14ba_decode,
};
