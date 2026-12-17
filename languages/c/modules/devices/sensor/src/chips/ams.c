/* TAOS, ams, ams-OSRAM: light, colour, spectral and ultraviolet sensors. */
#include <string.h>

#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * TSL2561: 1x, 101 ms. Lux with the data sheet's table for the T, FN and CL packages, whose counts are those of 16x and
 * 402 ms. The chip has no flag for new data.
 */

static bool tsl2561_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    static const struct { float ratio, b, m; } table[] = {
        {0.125f, 0.0304f, 0.0272f}, {0.250f, 0.0325f, 0.0440f}, {0.375f, 0.0351f, 0.0544f}, {0.50f, 0.0381f, 0.0624f},
        {0.61f, 0.0224f, 0.0310f}, {0.80f, 0.0128f, 0.0153f}, {1.30f, 0.00146f, 0.00112f},
    };
    (void)cal;
    if (le16(d) >= 37177 || le16(d + 2) >= 37177) return false;                             /* full scale at 101 ms */
    float ch0 = le16(d) * (16.0f * 322.0f / 81.0f), ch1 = le16(d + 2) * (16.0f * 322.0f / 81.0f);
    v[0] = 0.0f;
    for (uint8_t i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (ch1 <= table[i].ratio * ch0) {
            v[0] = table[i].b * ch0 - table[i].m * ch1;
            break;
        }
    }
    return true;
}

const sensor_chip_tst sensor_tsl2561_st = {
    .name_pc = "TSL2561", .address_u8 = 0x39, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x03), SENSOR_ID(0x03, 0x80)),    /* power on reads back as 3 */
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(220, 0x81, 0x01)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0xAC), SENSOR_READ(2, 0xAE)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"illuminance", "lx"}), .decode = tsl2561_decode,
};

/* TSL2591: 1x, 200 ms, up to about 90000 lx. The formula is the one the open drivers use. */

static bool tsl2591_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    float ch0 = le16(d), ch1 = le16(d + 2);
    (void)cal;
    if (ch0 >= 65535.0f || ch1 >= 65535.0f) return false;
    v[0] = ch0 > 0.0f ? (ch0 - ch1) * (1.0f - ch1 / ch0) * (408.0f / 200.0f) : 0.0f;
    return true;
}

const sensor_chip_tst sensor_tsl2591_st = {
    .name_pc = "TSL2591", .address_u8 = 0x29, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x50, 0xB2)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0xA0, 0x00), SENSOR_WRITE(0xA1, 0x01), SENSOR_WRITE(0xA0, 0x03)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(400, 0x01, 0x01, 0xB3), SENSOR_READ(4, 0xB4)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0xA0, 0x00)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"illuminance", "lx"}), .decode = tsl2591_decode,
};

/*
 * TCS34725: 4x, 103 ms (43 cycles), up to about 7000 lx of daylight. Lux and colour temperature as in the maker's
 * application note DN40; red, green and blue are parts of their sum.
 */

static bool tcs34725_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    float c = le16(d), r = le16(d + 2), g = le16(d + 4), b = le16(d + 6);
    (void)cal;
    if (c >= 43.0f * 1024.0f) return false;
    float ir = r + g + b > c ? (r + g + b - c) / 2.0f : 0.0f;
    r -= ir;
    g -= ir;
    b -= ir;
    float sum = r + g + b;
    v[0] = (0.136f * r + g - 0.444f * b) * 310.0f / (43.0f * 2.4f * 4.0f);
    if (v[0] < 0.0f) v[0] = 0.0f;
    v[1] = r > 0.0f ? 3810.0f * b / r + 1391.0f : 0.0f;
    v[2] = sum > 0.0f ? 100.0f * r / sum : 0.0f;
    v[3] = sum > 0.0f ? 100.0f * g / sum : 0.0f;
    v[4] = sum > 0.0f ? 100.0f * b / sum : 0.0f;
    return true;
}

const sensor_chip_tst sensor_tcs34725_st = {
    .name_pc = "TCS34725", .address_u8 = 0x29, .power_up_ms_u16 = 3,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x44, 0x92)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x81, 256 - 43), SENSOR_WRITE(0x8F, 0x01), SENSOR_WRITE_WAIT(3, 0x80, 0x01),
                                          SENSOR_WRITE(0x80, 0x03)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(250, 0x01, 0x01, 0x93), SENSOR_READ(8, 0xB4)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0x80, 0x01), SENSOR_WRITE(0x80, 0x03)),
    },
    .data_size_u16 = 8,
    SENSOR_CHANNELS({"illuminance", "lx"}, {"color_temperature", "K"}, {"red", "%"}, {"green", "%"}, {"blue", "%"}),
    .decode = tcs34725_decode,
};

/*
 * TCS3430: 16x, 100 ms, twice: channel 3 is the X filter, then the infrared one. Irradiance with the typical
 * responsivities of the data sheet (16x, 400 ms; white LED of 2700 K, 730 nm, 950 nm). No flag for new data.
 */

static bool tcs3430_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 5; i++) if (le16(d + 2 * i) >= 36 * 1024 - 1) return false;
    const float part = 400.0f / (36.0f * 2.78f);
    v[0] = le16(d + 6) * part / 74.0f;
    v[1] = le16(d + 2) * part / 62.0f;
    v[2] = le16(d) * part / 12.2f;
    v[3] = le16(d + 4) * part / 135.0f;
    v[4] = le16(d + 8) * part / 160.0f;
    return true;
}

const sensor_chip_tst sensor_tcs3430_st = {
    .name_pc = "TCS3430", .address_u8 = 0x39, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xDC, 0x92)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00), SENSOR_WRITE(0x81, 35)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00), SENSOR_WRITE(0x90, 0x02), SENSOR_WRITE_WAIT(108, 0x80, 0x03),
                                          SENSOR_READ(8, 0x94),
                                          SENSOR_WRITE(0x80, 0x00), SENSOR_WRITE(0x90, 0x0A), SENSOR_WRITE_WAIT(108, 0x80, 0x03),
                                          SENSOR_READ(2, 0x9A), SENSOR_WRITE(0x80, 0x00)),
    },
    .data_size_u16 = 10,
    SENSOR_CHANNELS({"channel_x", "uW/cm2"}, {"channel_y", "uW/cm2"}, {"channel_z", "uW/cm2"}, {"far_red", "uW/cm2"}, {"infrared", "uW/cm2"}),
    .decode = tcs3430_decode,
};

/*
 * TSL2585: 100 ms, visible and infrared 16x, UVA 256x. Irradiance with the typical responsivities of the data sheet
 * (white LED of 2700 K and 940 nm: 128x, 10 ms; 365 nm: 1024x, 10 ms); what the lamps leak into the other
 * channels is taken out. The UVA value is corrected with the factor the chip has from its maker.
 */

static float tsl2585_count(const uint8_t *d, uint8_t i)
{
    float counts = le16(d + 1 + 2 * i);
    return (d[0] & (4 >> i)) ? counts : counts * 16.0f;                                     /* bit clear: divided by 2^4 */
}

static bool tsl2585_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    if ((d[0] & 0x38) || le16(d + 1) >= 0xFFFE || le16(d + 3) >= 0xFFFE || le16(d + 5) >= 0xFFFE) return false;
    float visible = tsl2585_count(d, 0) * 7.97f / (73.7f * 10.0f);
    float infrared = tsl2585_count(d, 1) * 7.97f / (74.8f * 10.0f);
    float part = 73.7f / 74.8f;                                                             /* of white to infrared counts */
    v[0] = (visible - 0.013f * infrared / part) / (1.0f - 0.013f * 0.029f);
    v[1] = infrared - 0.029f * v[0] * part;
    float uva = tsl2585_count(d, 2) - v[1] * 0.002f * 74.8f * 10.0f * 1.93f;
    v[2] = uva * (7.42f / 1.93f) / (82.8f * 10.0f) / (1.0f - ((float)cal[0] - 127.0f) / 100.0f);
    for (uint8_t i = 0; i < 3; i++) if (v[i] < 0.0f) v[i] = 0.0f;
    return true;
}

const sensor_chip_tst sensor_tsl2585_st = {
    .name_pc = "TSL2585", .address_u8 = 0x39, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x5C, 0x92)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00), SENSOR_READ_CAL(1, 0x08),
                                          SENSOR_WRITE(0x81, 0x04), SENSOR_WRITE(0x83, 179, 0), SENSOR_WRITE(0x85, 399 & 0xFF, 399 >> 8),
                                          SENSOR_WRITE(0xD4, 0x55, 0x09), SENSOR_WRITE(0xDC, 0xE6, 0x07), SENSOR_WRITE(0x80, 0x03)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(250, 0x40, 0x40, 0x9D), SENSOR_READ(7, 0x94)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00)),
    },
    .cal_size_u16 = 1, .data_size_u16 = 7,
    SENSOR_CHANNELS({"white_light", "uW/cm2"}, {"infrared", "uW/cm2"}, {"ultraviolet", "uW/cm2"}), .decode = tsl2585_decode,
};

/*
 * AS7341: 32x, 100 ms (60 x 600 steps of 2.78 us), twice: the multiplexer gives the six ADCs to F1-F4, then to F5-F8,
 * each time with Clear and NIR. Irradiance with the counts of the data sheet's lamps (64x, 27.8 ms, 107.67 uW/cm2 of
 * a white LED of 2700 K; NIR: 128x, 100 ms, 98 uW/cm2 of 940 nm).
 */

static bool as7341_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    static const float counts[8] = {55, 110, 210, 390, 590, 840, 1350, 1070};
    const float ms = 60.0f * 600.0f * 0.00278f / 2.0f;                                         /* half the gain */
    (void)cal;
    if ((d[0] | d[13]) & 0x80) return false;                                                /* saturated */
    for (uint8_t i = 0; i < 4; i++) {
        v[i] = le16(d + 1 + 2 * i) * 107.67f / counts[i] * (27.8f / ms);
        v[4 + i] = le16(d + 14 + 2 * i) * 107.67f / counts[4 + i] * (27.8f / ms);
    }
    v[8] = le16(d + 9) * 107.67f / 1750.0f * (27.8f / ms);
    v[9] = le16(d + 11) * 98.0f / 5135.0f * 2.0f * (100.0f / ms);
    return true;
}

#define AS7341_CYCLE(...)   SENSOR_WRITE(0x80, 0x01), SENSOR_WRITE(0xAF, 0x10), SENSOR_WRITE(0x00, __VA_ARGS__), \
                            SENSOR_WRITE(0x80, 0x11), SENSOR_POLL(50, 0x10, 0x00, 0x80), SENSOR_WRITE(0x80, 0x03), \
                            SENSOR_POLL(250, 0x40, 0x40, 0xA3), SENSOR_READ(13, 0x94)

const sensor_chip_tst sensor_as7341_st = {
    .name_pc = "AS7341", .address_u8 = 0x39, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x92), .rx_len_u16 = 1, .mask_u8 = 0xFC, .value_u8 = 0x24}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x01), SENSOR_WRITE(0xA9, 0x00), SENSOR_WRITE(0x81, 59),
                                          SENSOR_WRITE(0xCA, 599 & 0xFF, 599 >> 8), SENSOR_WRITE(0xAA, 6)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(
            AS7341_CYCLE(0x30, 0x01, 0x00, 0x00, 0x00, 0x42, 0x00, 0x00, 0x50, 0x00, 0x00, 0x00, 0x20, 0x04, 0x00, 0x30, 0x01, 0x50, 0x00, 0x06),
            AS7341_CYCLE(0x00, 0x00, 0x00, 0x40, 0x02, 0x00, 0x10, 0x03, 0x50, 0x10, 0x03, 0x00, 0x00, 0x00, 0x24, 0x00, 0x00, 0x50, 0x00, 0x06)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00)),
    },
    .data_size_u16 = 26,
    SENSOR_CHANNELS({"band415", "uW/cm2"}, {"band445", "uW/cm2"}, {"band480", "uW/cm2"}, {"band515", "uW/cm2"}, {"band555", "uW/cm2"},
                    {"band590", "uW/cm2"}, {"band630", "uW/cm2"}, {"band680", "uW/cm2"}, {"clear", "uW/cm2"}, {"infrared", "uW/cm2"}),
    .decode = as7341_decode,
};

/*
 * AS7343 and TCS3448, the same chip but for the address: 32x, 50 ms (30 x 600 steps), eighteen channels in three
 * cycles. Irradiance with the TCS3448's table of typical responsivities (1024x, 27.8 ms, 155 mW/m2).
 */

static bool as7343_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    static const struct { uint8_t at; float counts; } band[12] = {          /* by wavelength: F1 F2 FZ F3 F4 F5 FY FXL F6 F7 F8 NIR */
        {12, 8144}, {6, 2495}, {0, 2830}, {7, 949}, {8, 4003}, {15, 1651}, {1, 3985}, {2, 5206}, {9, 3690}, {13, 5872}, {14, 1095}, {3, 8002},
    };
    const float scale = 15.5f * (1024.0f / 32.0f) * 27.8f / (30.0f * 600.0f * 0.00278f);
    (void)cal;
    if (d[0] & 0x80) return false;
    for (uint8_t i = 0; i < 12; i++) v[i] = le16(d + 1 + 2 * band[i].at) * scale / band[i].counts;
    v[12] = (le16(d + 9) + le16(d + 11)) * 0.5f * scale / 1129.0f;
    return true;
}

#define AS7343_JOBS { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0xBF, 0x10), SENSOR_ID(0x81, 0x5A), SENSOR_WRITE(0xBF, 0x00)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x01), SENSOR_WRITE(0x81, 29), SENSOR_WRITE(0xD4, 599 & 0xFF, 599 >> 8), \
                                          SENSOR_WRITE(0xC6, 6), SENSOR_WRITE(0xD6, 0x60), SENSOR_WRITE(0x80, 0x03)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(400, 0x40, 0x40, 0x90), SENSOR_READ(37, 0x94)), \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x80, 0x00)), \
    }
#define AS7343_CHANNELS SENSOR_CHANNELS( \
    {"band405", "uW/cm2"}, {"band425", "uW/cm2"}, {"band450", "uW/cm2"}, {"band475", "uW/cm2"}, {"band515", "uW/cm2"}, \
    {"band550", "uW/cm2"}, {"band555", "uW/cm2"}, {"band600", "uW/cm2"}, {"band640", "uW/cm2"}, {"band690", "uW/cm2"}, \
    {"band745", "uW/cm2"}, {"infrared", "uW/cm2"}, {"clear", "uW/cm2"})

const sensor_chip_tst sensor_as7343_st = {
    .name_pc = "AS7343", .address_u8 = 0x39, .power_up_ms_u16 = 5, .job_ast = AS7343_JOBS,
    .data_size_u16 = 37, AS7343_CHANNELS, .decode = as7343_decode,
};

const sensor_chip_tst sensor_tcs3448_st = {
    .name_pc = "TCS3448", .address_u8 = 0x59, .power_up_ms_u16 = 5, .job_ast = AS7343_JOBS,
    .data_size_u16 = 37, AS7343_CHANNELS, .decode = as7343_decode,
};

/*
 * AS7262: 16x, 2 x 101 ms, the six values its maker calibrated. The registers lie behind three real ones: 0 status
 * (bit 1: do not write yet, bit 0: an answer is there), 1 write, 2 read.
 */

static bool as7262_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 6; i++) {
        uint32_t bits = be32(d + 4 * i);
        if ((bits & 0x7F800000UL) == 0x7F800000UL) return false;                            /* not a number */
        memcpy(&v[i], &bits, sizeof(bits));
    }
    v[6] = (int8_t)d[24];
    return true;
}

#define AS7262_ASK(REG)         SENSOR_POLL(50, 0x02, 0x00, 0x00), SENSOR_WRITE(0x01, REG), SENSOR_POLL(50, 0x01, 0x01, 0x00)
#define AS7262_READ(REG)        AS7262_ASK(REG), SENSOR_READ(1, 0x02)
#define AS7262_READ4(REG)       AS7262_READ(REG), AS7262_READ((REG) + 1), AS7262_READ((REG) + 2), AS7262_READ((REG) + 3)
#define AS7262_WRITE(REG, VAL)  SENSOR_POLL(50, 0x02, 0x00, 0x00), SENSOR_WRITE(0x01, (REG) | 0x80), \
                                SENSOR_POLL(50, 0x02, 0x00, 0x00), SENSOR_WRITE(0x01, VAL)

const sensor_chip_tst sensor_as7262_st = {
    .name_pc = "AS7262", .address_u8 = 0x49, .power_up_ms_u16 = 1000,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x02), .rx_len_u16 = 1}, AS7262_ASK(0x00), SENSOR_ID(0x40, 0x02)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(AS7262_WRITE(0x05, 36), AS7262_WRITE(0x04, 0x28), SENSOR_PAUSE(210)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(AS7262_READ4(0x14), AS7262_READ4(0x18), AS7262_READ4(0x1C), AS7262_READ4(0x20),
                                          AS7262_READ4(0x24), AS7262_READ4(0x28), AS7262_READ(0x06)),
    },
    .data_size_u16 = 25,
    SENSOR_CHANNELS({"band450", "uW/cm2"}, {"band500", "uW/cm2"}, {"band550", "uW/cm2"}, {"band570", "uW/cm2"}, {"band600", "uW/cm2"},
                    {"band650", "uW/cm2"}, {"temperature", "degC"}), .decode = as7262_decode,
};

/* AS7331: one conversion of 64 ms at 16x per measurement; typical responsivities at 360, 300 and 260 nm (2048x, 64 ms). */

static bool as7331_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = le16(d + 2) * 128.0f / 385.0f;
    v[1] = le16(d + 4) * 128.0f / 347.0f;
    v[2] = le16(d + 6) * 128.0f / 794.0f;
    v[3] = le16(d) * 0.05f - 66.9f;
    return true;
}

const sensor_chip_tst sensor_as7331_st = {
    .name_pc = "AS7331", .address_u8 = 0x74, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0x00, 0x02), SENSOR_ID(0x21, 0x02)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x06, 0x76, 0x40, 0x40)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x83),
                                          {SENSOR_TX(0x00), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0x04, .value_u8 = 0x00, .patience_ms_u16 = 150},
                                          SENSOR_READ(8, 0x01)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x42)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0x00, 0x02)),
    },
    .data_size_u16 = 8,
    SENSOR_CHANNELS({"ultraviolet_a", "uW/cm2"}, {"ultraviolet_b", "uW/cm2"}, {"ultraviolet_c", "uW/cm2"}, {"temperature", "degC"}),
    .decode = as7331_decode,
};
