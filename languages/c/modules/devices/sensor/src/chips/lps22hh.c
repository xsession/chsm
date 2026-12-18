/* ST LPS22HH pressure and temperature (data sheet DocID030890, ST lps22hh-pid): WHO_AM_I 0x0F = 0xB3; 24 bits of 4096 LSB/hPa
   and 16 bits of 100 LSB/degC, low byte first. One shot (CTRL_REG2 bit 0) with ODR 000, then P_DA and T_DA in STATUS 0x27.
   In the tree this goes into st_environment.c beside the LPS22HB with its decoder. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool lps22hh_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)extend(le24(d), 24) / 4096.0f;
    v[1] = le16s(d + 3) / 100.0f;
    return true;
}

const sensor_chip_tst sensor_lps22hh_st = {
    .name_pc = "LPS22HH", .address_u8 = 0x5C, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xB3, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x11, 0x14), SENSOR_WRITE(0x11, 0x10), SENSOR_WRITE(0x10, 0x02)),  /* reset; increment; BDU, power down */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x11, 0x11), SENSOR_POLL(100, 0x03, 0x03, 0x27), SENSOR_READ(5, 0x28)),
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = lps22hh_decode,
};
