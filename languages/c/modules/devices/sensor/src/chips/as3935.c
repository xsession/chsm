/* ams/ScioSense AS3935 lightning sensor on I2C (0x03: ADD0 and ADD1 high). No identity register: the reset values of the AFE
   gain (0x00 = 0x24, indoor) and the reserved bit 7 of 0x02 (1) are checked. The configuration presets every register
   (0x96 to 0x3C) and calibrates the RC oscillators (0x96 to 0x3D), showing the TRCO on IRQ for 2 ms as the data sheet's
   procedure does, then waits for TRCO_CALIB_DONE and SRCO_CALIB_DONE (bit 7 of 0x3A and 0x3B, bit 6 would be NOK).
   A measurement reads the interrupt register (which lowers IRQ), the 21-bit energy and the distance of the last lightning:
   until the first one the distance is 0, and 0x3F says the storm is out of range; neither gives values. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool as3935_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    uint8_t km = d[4] & 0x3F;

    if (0 == km || 0x3F == km) return false;
    v[0] = (float)km;                                               /* 1: the storm is overhead */
    v[1] = (float)((uint32_t)(d[3] & 0x1F) << 16 | (uint32_t)d[2] << 8 | d[1]);
    return true;
}

const sensor_chip_tst sensor_as3935_st = {
    .name_pc = "AS3935", .address_u8 = 0x03, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x24, 0x00), {SENSOR_TX(0x02), .rx_len_u16 = 1, .mask_u8 = 0x80, .value_u8 = 0x80}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x3C, 0x96), SENSOR_WRITE(0x3D, 0x96), SENSOR_WRITE_WAIT(2, 0x08, 0x20),
                                          SENSOR_WRITE(0x08, 0x00), SENSOR_POLL(10, 0xC0, 0x80, 0x3A), SENSOR_POLL(10, 0xC0, 0x80, 0x3B)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(5, 0x03)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x25)),               /* PWD */
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x24), SENSOR_WRITE(0x3D, 0x96), SENSOR_WRITE_WAIT(2, 0x08, 0x20),
                                          SENSOR_WRITE(0x08, 0x00)),           /* the TRCO is calibrated again */
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"distance", "km"}, {"energy", ""}), .decode = as3935_decode,
};
