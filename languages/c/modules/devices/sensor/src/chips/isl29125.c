/* Renesas ISL29125 RGB light (data sheet FN8424.3; SparkFun ISL29125 library): ID 0x7D at 0x00; reset by 0x46 to 0x00;
   CONFIG1 0x0D = RGB, 10000 lx, 16 bits as SparkFun sets it. A full RGB cycle is 3 x 101 ms; GREEN, RED, BLUE low byte
   first from 0x09. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool isl29125_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = le16(d + 2) * (10000.0f / 65535.0f);
    v[1] = le16(d) * (10000.0f / 65535.0f);
    v[2] = le16(d + 4) * (10000.0f / 65535.0f);
    return true;
}

const sensor_chip_tst sensor_isl29125_st = {
    .name_pc = "ISL29125", .address_u8 = 0x44, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x7D, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x46), SENSOR_WRITE(0x02, 0x00), SENSOR_WRITE(0x03, 0x00),
                                          SENSOR_WRITE_WAIT(310, 0x01, 0x0D)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(6, 0x09)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(310, 0x01, 0x0D)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"red", "lx"}, {"green", "lx"}, {"blue", "lx"}), .decode = isl29125_decode,
};
