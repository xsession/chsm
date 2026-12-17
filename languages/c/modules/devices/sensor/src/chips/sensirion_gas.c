/*
 * Sensirion gas, CO2 and particle sensors: 16-bit commands, words with CRC-8 (0x31, start 0xFF). Between a command and its
 * answer the chip needs time, and it does not acknowledge a read before that.
 */
#include "sensor_chips.h"
#include "sensor_math.h"

#define COMMAND(MS, WORD, ...)      SENSOR_WRITE_WAIT(MS, (WORD) >> 8, (WORD) & 0xFF, ##__VA_ARGS__)
/* One byte of the answer to the command before has to fit; LEN has the bytes of the answer up to it. */
#define ANSWER_IS(LEN, AT, MASK, VALUE)  {.rx_len_u16 = (LEN), .at_u8 = (AT), .mask_u8 = (MASK), .value_u8 = (VALUE)}

/* SGP30: CO2 equivalent, TVOC and the raw signals. Made for one measurement a second; the first 15 s give 400 ppm and 0. */

static bool sgp30_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 4)) return false;
    for (uint8_t i = 0; i < 4; i++) v[i] = be16(d + 3 * i);
    return true;
}

const sensor_chip_tst sensor_sgp30_st = {
    .name_pc = "SGP30", .address_u8 = 0x58, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(COMMAND(10, 0x202F), ANSWER_IS(3, 1, 0xF0, 0x20)),     /* feature set 0x002x */
        [SENSOR_CONFIGURE] = SENSOR_STEPS(COMMAND(10, 0x2003)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(COMMAND(12, 0x2008), SENSOR_READ_ONLY(6), COMMAND(25, 0x2050), SENSOR_READ_ONLY(6)),
    },
    .data_size_u16 = 12,
    SENSOR_CHANNELS({"eco2", "ppm"}, {"tvoc", "ppb"}, {"hydrogen_raw", "ticks"}, {"ethanol_raw", "ticks"}), .decode = sgp30_decode,
};

/*
 * SGP40 and SGP41: raw signals for Sensirion's gas index algorithm, which wants one a second. The arguments say 50 % and
 * 25 degC, which turns the compensation off. The SGP41 conditions its NOx pixel first, for less than 10 s.
 */
#define SGP4X_AIR                   0x80, 0x00, 0xA2, 0x66, 0x66, 0x93

static bool sgp4x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 1)) return false;
    v[0] = be16(d);
    return true;
}

static bool sgp41_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    v[1] = be16(d + 3);
    return sensor_words_ok(d + 3, 1) && sgp4x_decode(cal, d, v);
}

const sensor_chip_tst sensor_sgp40_st = {
    .name_pc = "SGP40", .address_u8 = 0x59, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(COMMAND(320, 0x280E), ANSWER_IS(3, 0, 0xFF, 0xD4)),   /* self-test passed */
        [SENSOR_MEASURE]   = SENSOR_STEPS(COMMAND(30, 0x260F, SGP4X_AIR), SENSOR_READ_ONLY(3)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(COMMAND(1, 0x3615)),                                  /* heater off */
    },
    .data_size_u16 = 3, SENSOR_CHANNELS({"voc_raw", "ticks"}), .decode = sgp4x_decode,
};

const sensor_chip_tst sensor_sgp41_st = {
    .name_pc = "SGP41", .address_u8 = 0x59, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(COMMAND(320, 0x280E), ANSWER_IS(3, 0, 0xFF, 0xD4)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(COMMAND(9000, 0x2612, SGP4X_AIR)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(COMMAND(50, 0x2619, SGP4X_AIR), SENSOR_READ_ONLY(6)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(COMMAND(1, 0x3615)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"voc_raw", "ticks"}, {"nox_raw", "ticks"}), .decode = sgp41_decode,
};

/* SCD30: a measurement every 2 s, three floating-point numbers. Between them the ready flag makes a reading invalid. */

static float float_of(const uint8_t *d)
{
    union { uint32_t u32; float f32; } value = {.u32 = (uint32_t)be16(d) << 16 | be16(d + 3)};
    return value.f32;
}

static bool scd30_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 7) || be16(d) != 1) return false;
    v[0] = float_of(d + 3);
    v[1] = float_of(d + 9);
    v[2] = float_of(d + 15);
    return true;
}

const sensor_chip_tst sensor_scd30_st = {
    .name_pc = "SCD30", .address_u8 = 0x61, .power_up_ms_u16 = 2000,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(COMMAND(4, 0x0202), ANSWER_IS(3, 0, 0xFF, 0x00)),     /* it has no identity */
        [SENSOR_CONFIGURE] = SENSOR_STEPS(COMMAND(4, 0x4600, 0x00, 0x02, 0xE3), COMMAND(4, 0x0010, 0x00, 0x00, 0x81)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(COMMAND(4, 0x0202), SENSOR_READ_ONLY(3), COMMAND(4, 0x0300), SENSOR_READ_ONLY(18)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(COMMAND(4, 0x0104)),
        [SENSOR_WAKE]      = SENSOR_STEPS(COMMAND(4, 0x0010, 0x00, 0x00, 0x81)),
    },
    .data_size_u16 = 21, SENSOR_CHANNELS({"co2", "ppm"}, {"temperature", "degC"}, {"humidity", "%"}), .decode = scd30_decode,
};

/*
 * SCD40, SCD41 and SCD43: a measurement every 5 s. Each can be read once, and without a new one the chip does not
 * acknowledge, so the period should be 5 s or more.
 */

static bool scd4x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 3)) return false;
    v[0] = be16(d);
    v[1] = -45.0f + 175.0f * be16(d + 3) / 65535.0f;
    v[2] = 100.0f * be16(d + 6) / 65535.0f;
    return true;
}

/* An MCU that started anew may find the chip measuring: stop it, then look at the variant. */
#define SCD4X_JOBS(VARIANT) {                                                                                                   \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(COMMAND(500, 0x3F86), COMMAND(1, 0x202F), ANSWER_IS(3, 0, 0xF0, VARIANT)),            \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(COMMAND(1, 0x21B1)),                                                                  \
        [SENSOR_MEASURE]   = SENSOR_STEPS(COMMAND(1, 0xEC05), SENSOR_READ_ONLY(9)),                                             \
        [SENSOR_SLEEP]     = SENSOR_STEPS(COMMAND(500, 0x3F86)),                                                                \
        [SENSOR_WAKE]      = SENSOR_STEPS(COMMAND(1, 0x21B1)),                                                                  \
    }

const sensor_chip_tst sensor_scd40_st = {
    .name_pc = "SCD40", .address_u8 = 0x62, .power_up_ms_u16 = 30, .job_ast = SCD4X_JOBS(0x00),
    .data_size_u16 = 9, SENSOR_CHANNELS({"co2", "ppm"}, {"temperature", "degC"}, {"humidity", "%"}), .decode = scd4x_decode,
};

const sensor_chip_tst sensor_scd41_st = {
    .name_pc = "SCD41", .address_u8 = 0x62, .power_up_ms_u16 = 30, .job_ast = SCD4X_JOBS(0x10),
    .data_size_u16 = 9, SENSOR_CHANNELS({"co2", "ppm"}, {"temperature", "degC"}, {"humidity", "%"}), .decode = scd4x_decode,
};

const sensor_chip_tst sensor_scd43_st = {
    .name_pc = "SCD43", .address_u8 = 0x62, .power_up_ms_u16 = 30, .job_ast = SCD4X_JOBS(0x50),
    .data_size_u16 = 9, SENSOR_CHANNELS({"co2", "ppm"}, {"temperature", "degC"}, {"humidity", "%"}), .decode = scd4x_decode,
};

/* STCC4: a measurement every second, each to be read once; temperature and humidity of the SHT4x at its port. */

static bool stcc4_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 4)) return false;
    v[0] = be16s(d);
    v[1] = -45.0f + 175.0f * be16(d + 3) / 65535.0f;
    v[2] = -6.0f + 125.0f * be16(d + 6) / 65535.0f;
    return true;
}

const sensor_chip_tst sensor_stcc4_st = {
    .name_pc = "STCC4", .address_u8 = 0x64, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(COMMAND(1200, 0x3F86), COMMAND(1, 0x365B), ANSWER_IS(6, 4, 0xFF, 0x8A)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(COMMAND(1, 0x218B)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(COMMAND(1, 0xEC05), SENSOR_READ_ONLY(12)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(COMMAND(1200, 0x3F86)),
        [SENSOR_WAKE]      = SENSOR_STEPS(COMMAND(1, 0x218B)),
    },
    .data_size_u16 = 12, SENSOR_CHANNELS({"co2", "ppm"}, {"temperature", "degC"}, {"humidity", "%"}), .decode = stcc4_decode,
};

/*
 * SEN54, SEN55 and SEN66: particles, humidity, temperature, the gas indices and, in the SEN66, CO2, every second. A gas
 * value the module does not know yet reads 0 here; without particles or temperature the reading is invalid.
 */

static bool sen5x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!sensor_words_ok(d, 8) || be16(d) == 0xFFFF || be16(d + 15) == 0x7FFF) return false;
    for (uint8_t i = 0; i < 4; i++) v[i] = be16(d + 3 * i) / 10.0f;
    v[4] = be16s(d + 12) / 100.0f;
    v[5] = be16s(d + 15) / 200.0f;
    v[6] = be16(d + 18) == 0x7FFF ? 0.0f : be16s(d + 18) / 10.0f;
    return true;
}

static bool sen55_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    v[7] = be16(d + 21) == 0x7FFF ? 0.0f : be16s(d + 21) / 10.0f;
    return sen5x_decode(cal, d, v);
}

static bool sen66_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    v[8] = be16(d + 24) == 0xFFFF ? 0.0f : be16(d + 24);
    return sensor_words_ok(d + 24, 1) && sen55_decode(cal, d, v);
}

/* The product name has two letters in each word: "SE", "N5", "4". */
#define SEN5X_JOBS(LAST) {                                                                                                      \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(COMMAND(50, 0xD014), ANSWER_IS(9, 6, 0xFF, LAST)),                                    \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(COMMAND(50, 0x0021)),                                                                 \
        [SENSOR_MEASURE]   = SENSOR_STEPS(COMMAND(20, 0x03C4), SENSOR_READ_ONLY(24)),                                           \
        [SENSOR_SLEEP]     = SENSOR_STEPS(COMMAND(200, 0x0104)),                                                                \
        [SENSOR_WAKE]      = SENSOR_STEPS(COMMAND(50, 0x0021)),                                                                 \
    }

const sensor_chip_tst sensor_sen54_st = {
    .name_pc = "SEN54", .address_u8 = 0x69, .power_up_ms_u16 = 100, .job_ast = SEN5X_JOBS('4'), .data_size_u16 = 24,
    SENSOR_CHANNELS({"pm1", "ug/m3"}, {"pm25", "ug/m3"}, {"pm4", "ug/m3"}, {"pm10", "ug/m3"}, {"humidity", "%"},
                    {"temperature", "degC"}, {"voc_index", "index"}),
    .decode = sen5x_decode,
};

const sensor_chip_tst sensor_sen55_st = {
    .name_pc = "SEN55", .address_u8 = 0x69, .power_up_ms_u16 = 100, .job_ast = SEN5X_JOBS('5'), .data_size_u16 = 24,
    SENSOR_CHANNELS({"pm1", "ug/m3"}, {"pm25", "ug/m3"}, {"pm4", "ug/m3"}, {"pm10", "ug/m3"}, {"humidity", "%"},
                    {"temperature", "degC"}, {"voc_index", "index"}, {"nox_index", "index"}),
    .decode = sen55_decode,
};

const sensor_chip_tst sensor_sen66_st = {
    .name_pc = "SEN66", .address_u8 = 0x6B, .power_up_ms_u16 = 100,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(COMMAND(20, 0xD014), ANSWER_IS(9, 4, 0xFF, '6')),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(COMMAND(50, 0x0021)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(COMMAND(20, 0x0300), SENSOR_READ_ONLY(27)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(COMMAND(1400, 0x0104)),
        [SENSOR_WAKE]      = SENSOR_STEPS(COMMAND(50, 0x0021)),
    },
    .data_size_u16 = 27,
    SENSOR_CHANNELS({"pm1", "ug/m3"}, {"pm25", "ug/m3"}, {"pm4", "ug/m3"}, {"pm10", "ug/m3"}, {"humidity", "%"},
                    {"temperature", "degC"}, {"voc_index", "index"}, {"nox_index", "index"}, {"co2", "ppm"}),
    .decode = sen66_decode,
};
