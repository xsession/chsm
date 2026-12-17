/* ROHM: BH1750FVI ambient light sensor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* BH1750: one-time H-resolution measurement with the default MTreg (69): 1.2 counts per lux, at most 180 ms. */

static bool bh1750_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16(d) / 1.2f;
    return true;
}

const sensor_chip_tst sensor_bh1750_st = {
    .name_pc = "BH1750", .address_u8 = 0x23, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x01), SENSOR_WRITE(0x07)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(180, 0x20), SENSOR_READ_ONLY(2)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"illuminance", "lx"}), .decode = bh1750_decode,
};
