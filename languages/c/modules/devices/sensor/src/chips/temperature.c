/* Temperature sensors of Microchip, Analog Devices and NXP, and a fan controller. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* MCP9808: measures all the time, 250 ms at 0.0625 degrees. The three highest bits are limit flags. */

static bool mcp9808_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = extend(be16(d), 13) * 0.0625f;
    return true;
}

const sensor_chip_tst sensor_mcp9808_st = {
    .name_pc = "MCP9808", .address_u8 = 0x18, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(
            {SENSOR_TX(0x06), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0xFF, .value_u8 = 0x54},
            {SENSOR_TX(0x07), .rx_len_u16 = 2, .at_u8 = 0, .mask_u8 = 0xFF, .value_u8 = 0x04}),         /* the low byte is the revision */
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x08, 0x03), SENSOR_WRITE_WAIT(260, 0x01, 0x00, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x05)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x01, 0x00)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = mcp9808_decode,
};

/* ADT7410: 16-bit mode, a result every 240 ms; RDY is low when it is new. */

static bool adt7410_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16s(d) / 128.0f;
    return true;
}

const sensor_chip_tst sensor_adt7410_st = {
    .name_pc = "ADT7410", .address_u8 = 0x48, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x2F),
            {SENSOR_TX(0x0B), .rx_len_u16 = 1, .mask_u8 = 0xF8, .value_u8 = 0xC8}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x03, 0x80)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(500, 0x80, 0x00, 0x02), SENSOR_READ(2, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x03, 0xE0)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = adt7410_decode,
};

/* PCT2075: no identity; the idle time register, which an LM75 does not have, has to keep what is written. */

static bool pct2075_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (be16s(d) >> 5) * 0.125f;
    return true;
}

const sensor_chip_tst sensor_pct2075_st = {
    .name_pc = "PCT2075", .address_u8 = 0x37, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x04, 0x01), SENSOR_ID(0x01, 0x04)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(130, 0x01, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x01)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = pct2075_decode,
};

/* TC74: whole degrees. No identity; the six low bits of CONFIG always read 0. */

static bool tc74_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (int8_t)d[0];
    return true;
}

const sensor_chip_tst sensor_tc74a0_st = {
    .name_pc = "TC74A0", .address_u8 = 0x48, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x01), .rx_len_u16 = 1, .mask_u8 = 0x3F, .value_u8 = 0x00}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(300, 0x40, 0x40, 0x01), SENSOR_READ(1, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x80)),
    },
    .data_size_u16 = 1, SENSOR_CHANNELS({"temperature", "degC"}), .decode = tc74_decode,
};

/* EMC2101: its pin reads the fan's tachometer, the fan runs at full speed. The high byte of the remote temperature and the
   low byte of the tachometer come first: reading one holds the other. 127 degrees is an open or shorted diode. */

static bool emc2101_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    uint16_t tach = le16(d + 3);
    v[0] = (int8_t)d[0];
    v[1] = (be16s(d + 1) >> 5) * 0.125f;
    v[2] = tach == 0xFFFF || tach == 0 ? 0.0f : 5400000.0f / tach;                  /* 0xFFFF: the fan stands */
    return true;
}

const sensor_chip_tst sensor_emc2101_st = {
    .name_pc = "EMC2101", .address_u8 = 0x4C, .power_up_ms_u16 = 15,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID2(0x16, 0x28, 0xFD), SENSOR_ID(0x5D, 0xFE)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x03, 0x04), SENSOR_WRITE(0x4A, 0x28), SENSOR_WRITE(0x4D, 0x1F),
                                          SENSOR_WRITE(0x4C, 0x3F), SENSOR_WRITE_WAIT(100, 0x04, 0x09)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(1, 0x00), SENSOR_READ(1, 0x01), SENSOR_READ(1, 0x10), SENSOR_READ(1, 0x46), SENSOR_READ(1, 0x47)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x03, 0x44)),
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"temperature", "degC"}, {"external_temperature", "degC"}, {"fan_speed", "rpm"}), .decode = emc2101_decode,
};
