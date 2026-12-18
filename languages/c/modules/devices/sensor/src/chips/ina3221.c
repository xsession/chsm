/* TI INA3221 three-channel shunt and bus voltage monitor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* Shunt and bus voltage of channel 1, 2, 3 (registers 01..06): 12 bits and a sign in 15..3, 40 uV and 8 mV. The current
   assumes the 0.05 ohm shunts of Adafruit's breakout. The configuration's reset value (0x7127) converts all three channels
   continuously, 1.1 ms each, so a cycle takes 6.6 ms. Identity: manufacturer 0x5449 at FE, die 0x3220 at FF. */

#define INA3221_SHUNT_OHM   0.05f

static bool ina3221_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++)
    {
        v[2 * i] = (float)(be16s(d + 4 * i + 2) >> 3) * 0.008f;
        v[2 * i + 1] = (float)(be16s(d + 4 * i) >> 3) * (40e-6f / INA3221_SHUNT_OHM);
    }
    return true;
}

const sensor_chip_tst sensor_ina3221_st = {
    .name_pc = "INA3221", .address_u8 = 0x40, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x54, 0xFE), SENSOR_ID(0x32, 0xFF)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x00, 0x71, 0x27)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x01), SENSOR_READ(2, 0x02), SENSOR_READ(2, 0x03), SENSOR_READ(2, 0x04),
                                          SENSOR_READ(2, 0x05), SENSOR_READ(2, 0x06)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x71, 0x20)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x00, 0x71, 0x27)),
    },
    .data_size_u16 = 12,
    SENSOR_CHANNELS({"bus_voltage1", "V"}, {"current1", "A"}, {"bus_voltage2", "V"}, {"current2", "A"}, {"bus_voltage3", "V"},
                    {"current3", "A"}),
    .decode = ina3221_decode,
};
