/* MagnTek MT6701 angle encoder over I2C at 0x06 (data sheet rev 0.1; S-LABc MT6701 library): 0x03 holds angle bits 13..6,
   0x04 bits 5..0 in bits 7..2; read 0x03 first. No identity register. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool mt6701_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)((uint16_t)d[0] << 6 | d[1] >> 2) * (360.0f / 16384.0f);
    return true;
}

const sensor_chip_tst sensor_mt6701_st = {
    .name_pc = "MT6701", .address_u8 = 0x06, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(1, 0x03), SENSOR_READ(1, 0x04)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"angle", "deg"}), .decode = mt6701_decode,
};
