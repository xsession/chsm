/* Analog to digital converters: inputs that are voltages. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * ADS1115, ADS1015: the four inputs against ground one after the other, single conversions in the +-4.096 V range,
 * comparator off. Neither has an identity: bit 15 of the configuration reads 1 although 0 was written.
 */

#define ADS1X15_INPUT(N, RATE) SENSOR_WRITE(0x01, 0xC3 | (N) << 4, (RATE)), SENSOR_POLL(20, 0x80, 0x80, 0x01), SENSOR_READ(2, 0x00)

static bool ads1115_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 4; i++) v[i] = be16s(d + 2 * i) * (4.096f / 32768.0f);
    return true;
}

static bool ads1015_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 4; i++) v[i] = (be16s(d + 2 * i) >> 4) * (4.096f / 2048.0f);
    return true;
}

#define ADS1X15_IDENTIFY SENSOR_STEPS(SENSOR_WRITE(0x01, 0x05, 0x83), SENSOR_ID(0x85, 0x01))
#define ADS1X15_CHANNELS SENSOR_CHANNELS({"ain0", "V"}, {"ain1", "V"}, {"ain2", "V"}, {"ain3", "V"})

const sensor_chip_tst sensor_ads1115_st = {
    .name_pc = "ADS1115", .address_u8 = 0x48, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = ADS1X15_IDENTIFY,
        [SENSOR_MEASURE]   = SENSOR_STEPS(ADS1X15_INPUT(0, 0x83), ADS1X15_INPUT(1, 0x83), ADS1X15_INPUT(2, 0x83), ADS1X15_INPUT(3, 0x83)),
    },
    .data_size_u16 = 8,
    ADS1X15_CHANNELS, .decode = ads1115_decode,
};

const sensor_chip_tst sensor_ads1015_st = {
    .name_pc = "ADS1015", .address_u8 = 0x48, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = ADS1X15_IDENTIFY,
        [SENSOR_MEASURE]   = SENSOR_STEPS(ADS1X15_INPUT(0, 0x83), ADS1X15_INPUT(1, 0x83), ADS1X15_INPUT(2, 0x83), ADS1X15_INPUT(3, 0x83)),
    },
    .data_size_u16 = 8,
    ADS1X15_CHANNELS, .decode = ads1015_decode,
};

/*
 * NAU7802: a load cell on input 1, its bridge fed by the chip's regulator at 3.0 V, gain 128, 80 conversions a second
 * after the internal calibration. Volts = count * reference / 2^(23 + gain bits) as the Linux driver has it.
 */

static bool nau7802_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = extend(be24(d), 24) * (3000.0f / 1073741824.0f);   /* mV; 2^30 */
    return true;
}

const sensor_chip_tst sensor_nau7802_st = {
    .name_pc = "NAU7802", .address_u8 = 0x2A, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x01), SENSOR_WRITE(0x00, 0x02), SENSOR_POLL(10, 0x08, 0x08, 0x00),
                                          {SENSOR_TX(0x1F), .rx_len_u16 = 1, .mask_u8 = 0x0F, .value_u8 = 0x0F}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(
            SENSOR_WRITE(0x01, 0x2F), SENSOR_WRITE_WAIT(600, 0x00, 0x86), SENSOR_WRITE(0x02, 0x30), SENSOR_WRITE(0x15, 0x30),
            SENSOR_WRITE(0x02, 0x34), SENSOR_POLL(1000, 0x04, 0x00, 0x02),
            {SENSOR_TX(0x02), .rx_len_u16 = 1, .mask_u8 = 0x08, .value_u8 = 0x00},     /* CAL_ERR */
            SENSOR_WRITE(0x00, 0x96)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(150, 0x20, 0x20, 0x00), SENSOR_READ(3, 0x12)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x80)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(600, 0x00, 0x86), SENSOR_WRITE(0x00, 0x96)),
    },
    .data_size_u16 = 3,
    SENSOR_CHANNELS({"voltage", "mV"}), .decode = nau7802_decode,
};

/*
 * LTC2471, LTC2473: no registers and no identity. A read gives the result of the conversion the previous read started,
 * so the first one is thrown away; 208 conversions a second (4.8 ms each).
 */

static bool ltc2471_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16(d) * (1.25f / 65536.0f);
    return true;
}

static bool ltc2473_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16(d) * (2.5f / 65536.0f) - 1.25f;
    return true;
}

#define LTC247X_JOBS { \
    [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(6, 0x80)), \
    [SENSOR_MEASURE]   = SENSOR_STEPS({.rx_len_u16 = 2, .pause_ms_u16 = 6}, SENSOR_READ_ONLY(2)), \
    [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x90)), \
    [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(6, 0x80)), \
}

const sensor_chip_tst sensor_ltc2471_st = {
    .name_pc = "LTC2471", .address_u8 = 0x14, .power_up_ms_u16 = 5, .job_ast = LTC247X_JOBS, .data_size_u16 = 2,
    SENSOR_CHANNELS({"voltage", "V"}), .decode = ltc2471_decode,
};

const sensor_chip_tst sensor_ltc2473_st = {
    .name_pc = "LTC2473", .address_u8 = 0x14, .power_up_ms_u16 = 5, .job_ast = LTC247X_JOBS, .data_size_u16 = 2,
    SENSOR_CHANNELS({"voltage", "V"}), .decode = ltc2473_decode,
};
