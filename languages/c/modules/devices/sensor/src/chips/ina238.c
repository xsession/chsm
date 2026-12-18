/* TI INA238 16-bit power monitor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* Identity: manufacturer 0x5449 at 3E, device 0x238x at 3F. SHUNT_CAL = 819.2e6 x CURRENT_LSB x R_SHUNT, here for the 0.015 ohm
   shunt of Adafruit's breakout and CURRENT_LSB = 10 A / 2^15: 3750 = 0x0EA6. The reset ADC_CONFIG (0xFB68) converts bus,
   shunt and temperature continuously, 1052 us each. VBUS 3.125 mV, DIETEMP 125 mdegC in 15..4, POWER 24 bits of
   0.2 x CURRENT_LSB W. */

#define INA238_CURRENT_LSB  (10.0f / 32768.0f)

static bool ina238_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)be16(d) * 3.125e-3f;
    v[1] = (float)be16s(d + 2) * INA238_CURRENT_LSB;
    v[2] = (float)be24(d + 4) * 0.2f * INA238_CURRENT_LSB;
    v[3] = (float)(be16s(d + 7) >> 4) * 0.125f;
    return true;
}

const sensor_chip_tst sensor_ina238_st = {
    .name_pc = "INA238", .address_u8 = 0x40, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x54, 0x3E), {SENSOR_TX(0x3F), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0xF0, .value_u8 = 0x80},
                                          SENSOR_ID(0x23, 0x3F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x02, 0x0E, 0xA6), SENSOR_WRITE_WAIT(10, 0x01, 0xFB, 0x68)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x05), SENSOR_READ(2, 0x07), SENSOR_READ(3, 0x08), SENSOR_READ(2, 0x06)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x0B, 0x68)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x01, 0xFB, 0x68)),
    },
    .data_size_u16 = 9, SENSOR_CHANNELS({"bus_voltage", "V"}, {"current", "A"}, {"power", "W"}, {"temperature", "degC"}),
    .decode = ina238_decode,
};
