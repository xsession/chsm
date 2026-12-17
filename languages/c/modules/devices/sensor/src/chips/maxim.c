/* Maxim (Analog Devices): MAX44009 ambient light sensor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* MAX44009: automatic range, continuous; lux = 2^exponent x mantissa x 0.045 (high byte, then the low byte). */

static bool max44009_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    uint32_t exponent = d[0] >> 4, mantissa = (uint32_t)(d[0] & 0x0F) << 4 | (d[1] & 0x0F);
    (void)cal;
    if (exponent == 15) return false;
    v[0] = (float)(mantissa << exponent) * 0.045f;
    return true;
}

const sensor_chip_tst sensor_max44009_st = {
    .name_pc = "MAX44009", .address_u8 = 0x4A, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x02), .rx_len_u16 = 1, .mask_u8 = 0x30, .value_u8 = 0x00}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x00), SENSOR_WRITE_WAIT(120, 0x02, 0x80)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(1, 0x03), SENSOR_READ(1, 0x04)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x02, 0x03)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(120, 0x02, 0x80)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"illuminance", "lx"}), .decode = max44009_decode,
};
