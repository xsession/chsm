/* Converters for thermocouples and platinum resistors. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* MAX31855: 32 bits to read, nothing to write. No identity: two bits of the answer are always 0. */

static bool max31855_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (d[1] & 0x01) return false;                                              /* open or shorted */
    v[0] = (be16s(d) >> 2) * 0.25f;
    v[1] = (be16s(d + 2) >> 4) * 0.0625f;
    return true;
}

const sensor_chip_tst sensor_max31855_st = {
    .name_pc = "MAX31855", .spi_mode_u8 = 0, .power_up_ms_u16 = 200,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({.rx_len_u16 = 4, .at_u8 = 1, .mask_u8 = 0x02, .value_u8 = 0},
                                          {.rx_len_u16 = 4, .at_u8 = 3, .mask_u8 = 0x08, .value_u8 = 0}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ_ONLY(4)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"temperature", "degC"}, {"cold_junction_temperature", "degC"}), .decode = max31855_decode,
};

/* MAX31856 with a type K thermocouple: one conversion per measurement, 155 ms at most with the 60 Hz filter, with the test
   for an open thermocouple. No identity: a register has to keep what is written. */

static bool max31856_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (d[5] & 0x03) return false;                                              /* open, or a voltage out of range */
    v[0] = extend(be24(d + 2) >> 5, 19) * 0.0078125f;
    v[1] = (be16s(d) >> 2) * 0.015625f;
    return true;
}

const sensor_chip_tst sensor_max31856_st = {
    .name_pc = "MAX31856", .spi_mode_u8 = 1, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x81, 0x03), SENSOR_ID(0x03, 0x01)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x82, 0xFC), SENSOR_WRITE(0x80, 0x10), SENSOR_WRITE(0x89, 0x00)),    /* FAULT pin: open and voltage */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(156, 0x80, 0x50), SENSOR_POLL(100, 0x40, 0x00, 0x00), SENSOR_READ(6, 0x0A)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"temperature", "degC"}, {"cold_junction_temperature", "degC"}), .decode = max31856_decode,
};

/* MAX31865: the bias is only on while it measures. For a sensor with 3 wires bit 4 of the configuration has to be set as well.
   The reference resistor is the one of the usual breakout boards, 4.3 times the sensor's resistance at 0 degrees. */

static bool max31865_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    const float a = 3.9083e-3f, b = -5.775e-7f;
    if (d[1] & 0x01) return false;                                              /* a fault; the next measurement clears it */
    float r = (be16(d) >> 1) * (4.3f / 32768.0f);                               /* in parts of the resistance at 0 degrees */
    float t = (sensor_sqrt(a * a - 4.0f * b * (1.0f - r)) - a) / (2.0f * b);
    if (t < 0.0f) {
        float x = r * 100.0f;
        t = -242.02f + x * (2.2228f + x * (2.5859e-3f + x * (-4.8260e-6f + x * (-2.8183e-8f + x * 1.5243e-10f))));
    }
    v[0] = t;
    return true;
}

#define MAX31865_REST \
    .spi_mode_u8 = 1, .power_up_ms_u16 = 5, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x83, 0xFF, 0xFE), SENSOR_ID(0xFE, 0x04)),    /* no identity: a limit keeps its value */ \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x85, 0x00, 0x00)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x80, 0x82), SENSOR_WRITE_WAIT(56, 0x80, 0xA0), \
                                          SENSOR_READ(2, 0x01), SENSOR_WRITE(0x80, 0x00)), \
    }, \
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = max31865_decode

const sensor_chip_tst sensor_max31865_st = {
    .name_pc = "MAX31865", MAX31865_REST,
};

const sensor_chip_tst sensor_max31865_pt1000_st = {
    .name_pc = "MAX31865 PT1000", MAX31865_REST,
};

/* MCP9600, MCP9601 with a type K thermocouple: 18 bits, a result every 320 ms and the time to calculate it. */

static bool mcp960x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (d[6] & 0x10) return false;                                              /* input out of range; MCP9601: open */
    v[0] = be16s(d) * 0.0625f;
    v[1] = be16s(d + 4) * 0.0625f;
    return true;
}

#define MCP960X_JOBS(ID) \
    .address_u8 = 0x67, .power_up_ms_u16 = 10, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(ID, 0x20)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x05, 0x00), SENSOR_WRITE(0x06, 0x00)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x04, 0x00), SENSOR_POLL(800, 0x40, 0x40, 0x04), SENSOR_READ(6, 0x00), SENSOR_READ(1, 0x04)), \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x06, 0x01)), \
    }, \
    .data_size_u16 = 7, SENSOR_CHANNELS({"temperature", "degC"}, {"cold_junction_temperature", "degC"}), .decode = mcp960x_decode

const sensor_chip_tst sensor_mcp9600_st = {
    .name_pc = "MCP9600", MCP960X_JOBS(0x40),
};

const sensor_chip_tst sensor_mcp9601_st = {
    .name_pc = "MCP9601", MCP960X_JOBS(0x41),
};
