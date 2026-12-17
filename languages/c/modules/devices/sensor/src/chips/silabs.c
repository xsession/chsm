/* Silicon Labs: Si1145 UV index, ambient light and proximity sensor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * SI1145: visible, infrared, UV index and PS1 forced at the default gains. lux from the visible channel with the
 * sheet's 0.282 counts per lux of sunlight, after the 256 counts of dark offset; UV index = AUX / 100.
 */

static bool si1145_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (le16(d) == 0xFFFF) return false;
    v[0] = le16(d) > 256 ? (le16(d) - 256) / 0.282f : 0.0f;
    v[1] = le16(d + 10) / 100.0f;
    v[2] = le16(d + 4);
    return true;
}

const sensor_chip_tst sensor_si1145_st = {
    .name_pc = "SI1145", .address_u8 = 0x60, .power_up_ms_u16 = 25,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x45, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(
            SENSOR_WRITE(0x07, 0x17), SENSOR_WRITE(0x13, 0x29, 0x89, 0x02, 0x00), SENSOR_WRITE(0x0F, 0x03),
            SENSOR_WRITE(0x18, 0x00), SENSOR_WRITE(0x17, 0xB1), SENSOR_WRITE(0x18, 0xA1),
            SENSOR_POLL(20, 0xFF, 0x01, 0x20)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(5, 0x18, 0x07), SENSOR_READ(12, 0x22)),
    },
    .data_size_u16 = 12,
    SENSOR_CHANNELS({"illuminance", "lx"}, {"ultraviolet_index", "UVI"}, {"proximity_counts", "counts"}),
    .decode = si1145_decode,
};
