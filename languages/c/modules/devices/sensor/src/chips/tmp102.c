/* TI TMP102 temperature sensor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* TMP102: 12 bits from bit 4 on, 0.0625 degC per bit; with EM (bit 0 set) 13 bits from bit 3 on. No identity register: the
   read-only resolution bits R1 R0 of CONFIG read 11. Continuous at 4 Hz, the first conversion takes 26 ms (35 ms at most). */

static bool tmp102_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    uint16_t raw = be16(d);
    (void)cal;
    v[0] = (raw & 1) ? (float)extend(raw >> 3, 13) * 0.0625f : (float)extend(raw >> 4, 12) * 0.0625f;
    return true;
}

const sensor_chip_tst sensor_tmp102_st = {
    .name_pc = "TMP102", .address_u8 = 0x48, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x01), .rx_len_u16 = 2, .mask_u8 = 0x60, .value_u8 = 0x60}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(35, 0x01, 0x60, 0xA0)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x61, 0xA0)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(35, 0x01, 0x60, 0xA0)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = tmp102_decode,
};
