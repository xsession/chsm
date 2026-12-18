/* NXP LM75A temperature sensor and thermostat. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* Temperature (0x00): 11 bits and a sign on the left, 0.125 degC, a new one every 100 ms. No identity register: bits 7..5 of
   the configuration (0x01) are reserved and read 0, and Tos (0x03) is 80 degC (0x50 in its high byte) after power-on. */

static bool lm75a_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)(be16s(d) >> 5) * 0.125f;
    return true;
}

const sensor_chip_tst sensor_lm75a_st = {
    .name_pc = "LM75A", .address_u8 = 0x48, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x01), .rx_len_u16 = 1, .mask_u8 = 0xE0, .value_u8 = 0x00}, SENSOR_ID(0x50, 0x03)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(110, 0x01, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x01)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(110, 0x01, 0x00)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = lm75a_decode,
};
