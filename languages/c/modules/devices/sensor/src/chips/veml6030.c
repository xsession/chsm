/* Vishay VEML6030 ambient light (data sheet rev 1.8; Linux veml6030.c). Words low byte first. ID 0x07: low byte 0x81.
   Configuration as Linux starts it: gain 1/8, 100 ms (0x1000), then the shutdown bit cleared: 0.5376 lx per count
   (0.0042 at gain 2 and 800 ms, doubling for each halving). The first value is there after one integration time. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool veml6030_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = le16(d) * 0.5376f;
    return true;
}

const sensor_chip_tst sensor_veml6030_st = {
    .name_pc = "VEML6030", .address_u8 = 0x48, .power_up_ms_u16 = 3,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x07), .rx_len_u16 = 2, .at_u8 = 0, .mask_u8 = 0xFF, .value_u8 = 0x81}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x01, 0x10), SENSOR_WRITE_WAIT(110, 0x00, 0x00, 0x10)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x04)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x01, 0x10)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(110, 0x00, 0x00, 0x10)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"illuminance", "lx"}), .decode = veml6030_decode,
};
