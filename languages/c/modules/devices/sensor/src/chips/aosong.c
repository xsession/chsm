/* Aosong / ASAIR humidity sensors. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* AHT20, DHT20, AM2301B, AM2315C: status, 20 bits of humidity, 20 bits of temperature, CRC-8 (0x31, start 0xFF). */

static bool aht20_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if ((d[0] & 0x80) != 0 || sensor_crc8(d, 6, 0x31, 0xFF) != d[6]) return false;
    v[0] = ((uint32_t)(d[3] & 0x0F) << 16 | be16(d + 4)) * (200.0f / 1048576.0f) - 50.0f;
    v[1] = (be24(d + 1) >> 4) * (100.0f / 1048576.0f);
    return true;
}

#define AHT20_MEASURE \
    [SENSOR_MEASURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(80, 0xAC, 0x33, 0x00), \
                                    {.rx_len_u16 = 1, .mask_u8 = 0x80, .value_u8 = 0x00, .patience_ms_u16 = 100}, SENSOR_READ_ONLY(7))
#define AHT20_REST \
    .data_size_u16 = 7, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = aht20_decode

/* Reset, initialise, then not busy and calibrated. */
#define AHT20_JOBS \
    .address_u8 = 0x38, .power_up_ms_u16 = 40, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(20, 0xBA), SENSOR_WRITE_WAIT(10, 0xBE, 0x08, 0x00), SENSOR_POLL(100, 0x88, 0x08, 0x71)), \
        AHT20_MEASURE, \
    }, \
    AHT20_REST

const sensor_chip_tst sensor_aht20_st = {
    .name_pc = "AHT20", AHT20_JOBS,
};

const sensor_chip_tst sensor_am2301b_st = {
    .name_pc = "AM2301B", AHT20_JOBS,
};

const sensor_chip_tst sensor_am2315c_st = {
    .name_pc = "AM2315C", AHT20_JOBS,
};

/* DHT20: ready when bits 3 and 4 of the status are set, without a command to initialise it. */
const sensor_chip_tst sensor_dht20_st = {
    .name_pc = "DHT20", .address_u8 = 0x38, .power_up_ms_u16 = 100,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x71), .rx_len_u16 = 1, .mask_u8 = 0x18, .value_u8 = 0x18, .pause_ms_u16 = 10}),
        AHT20_MEASURE,
    },
    AHT20_REST,
};

/* AM2320, AM2321, AM2315: frames like Modbus. The chip sleeps and does not acknowledge the first transfer: that wakes it, and
   the sensor machine repeats what was not acknowledged. An answer has the values of the measurement after the one before;
   the chip wants 2 s between two, the period is the application's. */

static bool am2320_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    uint16_t crc = 0xFFFF;
    for (uint8_t i = 0; i < 6; i++) {
        crc ^= d[i];
        for (uint8_t bit = 0; bit < 8; bit++) crc = (uint16_t)(crc & 1 ? crc >> 1 ^ 0xA001 : crc >> 1);
    }
    if (d[0] != 0x03 || d[1] != 4 || crc != le16(d + 6)) return false;
    float tenths = be16(d + 4) & 0x7FFF;
    v[0] = (d[4] & 0x80 ? -tenths : tenths) * 0.1f;
    v[1] = be16(d + 2) * 0.1f;
    return true;
}

#define AM2320_JOBS \
    .address_u8 = 0x5C, .power_up_ms_u16 = 1000, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0x03, 0x00, 0x04),            /* no identity: the frame has to be right */ \
                                          {.rx_len_u16 = 8, .at_u8 = 1, .mask_u8 = 0xFF, .value_u8 = 0x04}), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(3, 0x03, 0x00, 0x04), SENSOR_READ_ONLY(8)), \
    }, \
    .data_size_u16 = 8, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"}), .decode = am2320_decode

const sensor_chip_tst sensor_am2320_st = {
    .name_pc = "AM2320", AM2320_JOBS,
};

const sensor_chip_tst sensor_am2321_st = {
    .name_pc = "AM2321", AM2320_JOBS,
};

const sensor_chip_tst sensor_am2315_st = {
    .name_pc = "AM2315", AM2320_JOBS,
};
