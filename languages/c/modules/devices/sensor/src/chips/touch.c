/* Touch sensors. A channel "touched" is a number with one bit for each electrode, electrode 0 in bit 0. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* MPR121: 12 electrodes, automatic configuration for 3.3 V, the filters that NXP proposes. It has no identity but its reset values. */

static bool mpr121_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = le16(d) & 0x0FFF;
    return (d[1] & 0x80) == 0;                                  /* bit 7: over-current at the REXT pin */
}

#define MPR121_PAIR     12, 6                                   /* touch and release threshold */

const sensor_chip_tst sensor_mpr121_st = {
    .name_pc = "MPR121", .address_u8 = 0x5A, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(1, 0x80, 0x63), SENSOR_WRITE(0x5E, 0x00), SENSOR_ID(0x24, 0x5D), SENSOR_ID(0x10, 0x5C)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(
            SENSOR_WRITE(0x2B, 0x01, 0x01, 0x0E, 0x00, 0x01, 0x05, 0x01, 0x00, 0x00, 0x00, 0x00),
            SENSOR_WRITE(0x41, MPR121_PAIR, MPR121_PAIR, MPR121_PAIR, MPR121_PAIR, MPR121_PAIR, MPR121_PAIR,
                         MPR121_PAIR, MPR121_PAIR, MPR121_PAIR, MPR121_PAIR, MPR121_PAIR, MPR121_PAIR),
            SENSOR_WRITE(0x5B, 0x00, 0x10, 0x20), SENSOR_WRITE(0x7B, 0x0B), SENSOR_WRITE(0x7D, 200, 130, 180),
            SENSOR_WRITE_WAIT(100, 0x5E, 0x8C)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x5E, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(100, 0x5E, 0x8C)),
    },
    .data_size_u16 = 2,
    SENSOR_CHANNELS({"touched", ""}), .decode = mpr121_decode,
};

/* CAP1188 on I2C: any number of touches at a time. Bit 0 of register 0 holds the status of inputs that were released. */

static bool touched_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = d[0];
    return true;
}

const sensor_chip_tst sensor_cap1188_st = {
    .name_pc = "CAP1188", .address_u8 = 0x29, .power_up_ms_u16 = 250,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x50, 0xFD), SENSOR_ID(0x5D, 0xFE)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00), SENSOR_WRITE(0x2A, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00), SENSOR_READ(1, 0x03)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x10)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(200, 0x00, 0x00)),
    },
    .data_size_u16 = 1,
    SENSOR_CHANNELS({"touched", ""}), .decode = touched_decode,
};

/* AT42QT1070: all keys out of the group in which only one is reported; an average of 8 samples, as after power-up. */
const sensor_chip_tst sensor_at42qt1070_st = {
    .name_pc = "AT42QT1070", .address_u8 = 0x1B, .power_up_ms_u16 = 255,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x2E, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(
            SENSOR_WRITE(0x27, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20), SENSOR_WRITE_WAIT(5, 0x38, 0x01), SENSOR_POLL(1000, 0x80, 0x00, 0x02)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(1, 0x03)),
    },
    .data_size_u16 = 1,
    SENSOR_CHANNELS({"touched", ""}), .decode = touched_decode,
};

/*
 * TSC2046 (ADS7846, XPT2046): positions against the plates in 12 bits, the rest against the internal 2.5 V. The touch
 * resistance needs the one of the X plate: TSC2046_PLATE_X is usual for small screens, measure it on yours. 0 ohm: not touched.
 */

#define TSC2046_PLATE_X     400.0f                              /* ohm */
#define TSC2046_POSITION(CH) SENSOR_READ(2, 0x80 | (CH) << 4)
#define TSC2046_VOLTAGE(CH)  SENSOR_READ(2, 0x86 | (CH) << 4)   /* single-ended, the reference stays on */

static bool tsc2046_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    uint16_t code[7];

    (void)cal;
    for (uint8_t i = 0; i < 7; i++) code[i] = (be16(d + 2 * i) >> 3) & 0x0FFF;
    bool touched = code[2] > 40;                                /* Z1 */
    v[0] = touched ? code[0] / 40.96f : 0.0f;
    v[1] = touched ? code[1] / 40.96f : 0.0f;
    v[2] = touched ? TSC2046_PLATE_X * code[0] / 4096.0f * ((float)code[3] / code[2] - 1.0f) : 0.0f;
    v[3] = code[4] * (4.0f * 2.5f / 4096.0f);
    v[4] = (code[6] - code[5]) * (2500.0f / 4096.0f) * 2.573f - 273.0f;
    return code[6] > code[5];
}

const sensor_chip_tst sensor_tsc2046_st = {
    .name_pc = "TSC2046", .spi_mode_u8 = 0, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x80 | 5 << 4, 0x00, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_PAUSE(1)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(
            TSC2046_POSITION(5), TSC2046_POSITION(1), TSC2046_POSITION(3), TSC2046_POSITION(4),
            SENSOR_WRITE_WAIT(10, 0x86 | 2 << 4, 0x00, 0x00), TSC2046_VOLTAGE(2), TSC2046_VOLTAGE(0), TSC2046_VOLTAGE(7),
            SENSOR_WRITE(0x80 | 1 << 4, 0x00, 0x00)),           /* reference off, PENIRQ on */
    },
    .data_size_u16 = 14,
    SENSOR_CHANNELS({"x", "%"}, {"y", "%"}, {"touch_resistance", "ohm"}, {"battery", "V"}, {"temperature", "degC"}), .decode = tsc2046_decode,
};

/* Adafruit 4026, soil moisture with the seesaw firmware: module and function, a pause, then the answer. */

static bool seesaw_soil_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16(d);
    v[1] = (int32_t)be32(d + 2) / 65536.0f;
    return be16(d) != 0xFFFF;
}

const sensor_chip_tst sensor_seesaw_soil_st = {
    .name_pc = "Seesaw soil", .address_u8 = 0x36, .power_up_ms_u16 = 500,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(1, 0x00, 0x01), {.rx_len_u16 = 1, .mask_u8 = 0xFF, .value_u8 = 0x55},
            SENSOR_WRITE_WAIT(1, 0x00, 0x02), {.rx_len_u16 = 2, .at_u8 = 0, .mask_u8 = 0xFF, .value_u8 = 4026 >> 8},
            SENSOR_WRITE_WAIT(1, 0x00, 0x02), {.rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0xFF, .value_u8 = 4026 & 0xFF}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_PAUSE(1)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(5, 0x0F, 0x10), SENSOR_READ_ONLY(2), SENSOR_WRITE_WAIT(5, 0x00, 0x04), SENSOR_READ_ONLY(4)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS({"moisture", ""}, {"temperature", "degC"}), .decode = seesaw_soil_decode,
};
