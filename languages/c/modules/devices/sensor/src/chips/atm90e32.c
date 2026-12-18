/* Microchip ATM90E32AS poly-phase energy meter on SPI, from the data sheet Atmel-46003B (4.2 SPI frame: bit 15 = read, 10-bit
   address, 16 data bits, one register per CS frame; SoftReset 70h = 789Ah; CfgRegAccEn 7Fh; MeterEn 00h; tables 13..15 for
   the units) and the register use of the ESPHome atm90e32 component. The part has no ID register: the check reads the
   power-on value of SagPeakDetCfg (05h = 143Fh) after a soft reset. Measure reads UrmsA..C (D9h..DBh, 0.01 V), IrmsA..C
   (DDh..DFh, 0.001 A), PFmeanA..C (BDh..BFh, signed 0.001), Freq (F8h, 0.01 Hz) and Temp (FCh, signed 1 degC). */
#include "sensor_chips.h"
#include "sensor_math.h"

#define ATM90E32_RD(REG)        SENSOR_READ(2, 0x80 | ((REG) >> 8), (REG) & 0xFF)
#define ATM90E32_WR(REG, VAL)   SENSOR_WRITE((REG) >> 8, (REG) & 0xFF, (VAL) >> 8, (VAL) & 0xFF)

static bool atm90e32_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++)
    {
        v[i] = (float)be16(d + 2 * i) * 0.01f;                       /* voltage A..C */
        v[3 + i] = (float)be16(d + 6 + 2 * i) * 0.001f;              /* current A..C */
        v[6 + i] = (float)be16s(d + 12 + 2 * i) * 0.001f;            /* power factor A..C */
    }
    v[9] = (float)be16(d + 18) * 0.01f;
    v[10] = (float)be16s(d + 20);
    return true;
}

const sensor_chip_tst sensor_atm90e32_st = {
    .name_pc = "ATM90E32", .address_u8 = 0x00, .spi_mode_u8 = 0, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(6, 0x00, 0x70, 0x78, 0x9A), SENSOR_ID(0x14, 0x80, 0x05)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(ATM90E32_WR(0x7F, 0x55AA), ATM90E32_WR(0x00, 0x0001), ATM90E32_WR(0x7F, 0x0000)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(ATM90E32_RD(0xD9), ATM90E32_RD(0xDA), ATM90E32_RD(0xDB),
                                          ATM90E32_RD(0xDD), ATM90E32_RD(0xDE), ATM90E32_RD(0xDF),
                                          ATM90E32_RD(0xBD), ATM90E32_RD(0xBE), ATM90E32_RD(0xBF),
                                          ATM90E32_RD(0xF8), ATM90E32_RD(0xFC)),
    },
    .data_size_u16 = 22,
    SENSOR_CHANNELS({"voltage_a", "V"}, {"voltage_b", "V"}, {"voltage_c", "V"},
                    {"current_a", "A"}, {"current_b", "A"}, {"current_c", "A"},
                    {"power_factor_a", ""}, {"power_factor_b", ""}, {"power_factor_c", ""},
                    {"frequency", "Hz"}, {"temperature", "degC"}),
    .decode = atm90e32_decode,
};
