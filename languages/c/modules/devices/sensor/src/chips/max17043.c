/* Maxim MAX17043 one-cell Li+ fuel gauge. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* VCELL (0x02): 12 bits in 15..4, 1.25 mV. SOC (0x04): high byte %, low byte 1/256 %. MODE (0x06) = 0x4000 quick-starts:
   the first VCELL comes after 125 ms, then one every 500 ms. No identity register: VERSION (0x08) has a high byte of 0. */

static bool max17043_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)(be16(d) >> 4) * 1.25e-3f;
    v[1] = (float)d[2] + (float)d[3] / 256.0f;
    return true;
}

const sensor_chip_tst sensor_max17043_st = {
    .name_pc = "MAX17043", .address_u8 = 0x36, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x00, 0x08)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(200, 0x06, 0x40, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x02), SENSOR_READ(2, 0x04)),
    },
    .data_size_u16 = 4, SENSOR_CHANNELS({"voltage", "V"}, {"state_of_charge", "%"}), .decode = max17043_decode,
};
