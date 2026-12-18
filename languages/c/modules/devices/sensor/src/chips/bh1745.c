/* ROHM BH1745NUC colour (data sheet rev 002; Linux bh1745.c, Pimoroni bh1745-python): part ID 0x0B in bits 5..0 of 0x40,
   manufacturer 0xE0 at 0x92. Reset, 160 ms, RGBC_EN with gain 1x, MODE_CONTROL3 = 0x02; poll VALID (0x42 bit 7, at most
   225 ms) and read R, G, B, C low byte first from 0x50. Counts at 1x and 160 ms. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool bh1745_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 4; i++) v[i] = le16(d + 2 * i);
    return true;
}

const sensor_chip_tst sensor_bh1745_st = {
    .name_pc = "BH1745", .address_u8 = 0x38, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x40), .rx_len_u16 = 1, .mask_u8 = 0x3F, .value_u8 = 0x0B}, SENSOR_ID(0xE0, 0x92)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x40, 0xC0), SENSOR_WRITE(0x41, 0x00), SENSOR_WRITE(0x42, 0x10), SENSOR_WRITE(0x44, 0x02)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(250, 0x80, 0x80, 0x42), SENSOR_READ(8, 0x50)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x42, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x42, 0x10), SENSOR_WRITE(0x44, 0x02)),
    },
    .data_size_u16 = 8, SENSOR_CHANNELS({"red", "counts"}, {"green", "counts"}, {"blue", "counts"}, {"clear", "counts"}), .decode = bh1745_decode,
};
