/* TI temperature sensors: 16-bit registers behind a pointer, high byte first. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* An identity word: both of its bytes. */
#define WORD_ID(REG, HIGH, LOW) \
    {SENSOR_TX(REG), .rx_len_u16 = 2, .at_u8 = 0, .mask_u8 = 0xFF, .value_u8 = (HIGH)}, \
    {SENSOR_TX(REG), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0xFF, .value_u8 = (LOW)}

/* TMP117, TMP119: one shot, 8 averages of at most 17.5 ms; the chip shuts down after it. */

static bool tmp11x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16s(d) * 0.0078125f;
    return be16(d) != 0x8000;                                                   /* no conversion yet */
}

#define TMP11X_JOBS(ID_HIGH) \
    .power_up_ms_u16 = 2, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(WORD_ID(0x0F, ID_HIGH, 0x17)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0x01, 0x00, 0x02), SENSOR_WRITE(0x01, 0x04, 0x20)), /* reset, shutdown */ \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(140, 0x01, 0x0C, 0x20), SENSOR_POLL(50, 0x20, 0x20, 0x01), SENSOR_READ(2, 0x00)), \
    }, \
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = tmp11x_decode

const sensor_chip_tst sensor_tmp117_st = {
    .name_pc = "TMP117", .address_u8 = 0x48, TMP11X_JOBS(0x01),
};

const sensor_chip_tst sensor_tmp119_st = {
    .name_pc = "TMP119", .address_u8 = 0x48, TMP11X_JOBS(0x21),
};

/* TMP006: the voltage of the thermopile and the die's temperature; the object's temperature by TI's formula. S0 belongs to
   the optics of the board and is found by calibration. */

#define TMP006_S0   6.4e-14f

static bool tmp006_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    float voltage = be16s(d) * 156.25e-9f;
    float die = (be16s(d + 2) >> 2) * 0.03125f;
    float kelvin = die + 273.15f;
    float dt = die - 25.0f;
    float s = TMP006_S0 * (1.0f + 1.75e-3f * dt - 1.678e-5f * dt * dt);
    float offset = -2.94e-5f - 5.7e-7f * dt + 4.63e-9f * dt * dt;
    float u = voltage - offset;
    float square = kelvin * kelvin;
    float fourth = square * square + (u + 13.4f * u * u) / s;
    if (fourth < 0.0f) return false;
    v[0] = die;
    v[1] = sensor_sqrt(sensor_sqrt(fourth)) - 273.15f;
    return true;
}

const sensor_chip_tst sensor_tmp006_st = {
    .name_pc = "TMP006", .address_u8 = 0x40, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(WORD_ID(0xFE, 0x54, 0x49), WORD_ID(0xFF, 0x00, 0x67)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x02, 0x71, 0x00)),          /* on, DRDY enabled, 4 per second */
        [SENSOR_MEASURE]   = SENSOR_STEPS({SENSOR_TX(0x02), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0x80, .value_u8 = 0x80, .patience_ms_u16 = 600},
                                          SENSOR_READ(2, 0x00), SENSOR_READ(2, 0x01)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x02, 0x00, 0x00)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"temperature", "degC"}, {"object_temperature", "degC"}), .decode = tmp006_decode,
};

/* TMP007: calculates the object's temperature itself. */

static bool tmp007_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (d[3] & 0x01) return false;                                              /* nDV: the chip could not calculate it */
    v[0] = (be16s(d) >> 2) * 0.03125f;
    v[1] = (be16s(d + 2) >> 2) * 0.03125f;
    return true;
}

const sensor_chip_tst sensor_tmp007_st = {
    .name_pc = "TMP007", .address_u8 = 0x40, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(WORD_ID(0x1F, 0x00, 0x78)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x02, 0x10, 0x40)),          /* on, 1 conversion of 0.26 s, transient correction */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(600, 0x40, 0x40, 0x04), SENSOR_READ(2, 0x01), SENSOR_READ(2, 0x03)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x02, 0x00, 0x40)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"temperature", "degC"}, {"object_temperature", "degC"}), .decode = tmp007_decode,
};

/* LM73: stays in shutdown and converts once per measurement, 14 bits in at most 112 ms. */

static bool lm73_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16s(d) * 0.0078125f;
    return true;
}

const sensor_chip_tst sensor_lm73_st = {
    .name_pc = "LM73", .address_u8 = 0x48, .power_up_ms_u16 = 14,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(WORD_ID(0x07, 0x01, 0x90)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x01, 0xE0), SENSOR_WRITE(0x04, 0x60)),      /* shutdown, no alert; 14 bits */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(80, 0x01, 0xE4), SENSOR_POLL(40, 0x01, 0x01, 0x04), SENSOR_READ(2, 0x00)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = lm73_decode,
};

/* TMP468: the local sensor and 8 remote diodes, 17 ms each at most. It is locked after power-on. */

static bool tmp468_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 9; i++) v[i] = be16s(d + 2 * i) * 0.0078125f;
    return true;
}

const sensor_chip_tst sensor_tmp468_st = {
    .name_pc = "TMP468", .address_u8 = 0x48, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(WORD_ID(0xFE, 0x54, 0x49), WORD_ID(0xFF, 0x04, 0x68)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0xC4, 0xEB, 0x19), SENSOR_WRITE_WAIT(155, 0x30, 0xFF, 0x9C)),   /* unlock; all channels, no pauses */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(18, 0x80)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x30, 0xFF, 0xBC)),
    },
    .data_size_u16 = 18, SENSOR_CHANNELS({"temperature", "degC"}, {"remote_temperature1", "degC"}, {"remote_temperature2", "degC"},
        {"remote_temperature3", "degC"}, {"remote_temperature4", "degC"}, {"remote_temperature5", "degC"}, {"remote_temperature6", "degC"},
        {"remote_temperature7", "degC"}, {"remote_temperature8", "degC"}), .decode = tmp468_decode,
};
