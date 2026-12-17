/* Maxim MAX6675, a type K thermocouple: 16 bits to read, nothing to write. D15 is always 0 and D1 (the device ID) low; D2 is
   high while the thermocouple is open. A read stops the conversion that runs and the next starts when CS goes high again, so
   each measurement waits the longest conversion time (0.22 s) after the read before. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool max6675_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (d[1] & 0x04) return false;                                              /* open thermocouple */
    v[0] = (float)((be16(d) >> 3) & 0x0FFF) * 0.25f;
    return true;
}

const sensor_chip_tst sensor_max6675_st = {
    .name_pc = "MAX6675", .spi_mode_u8 = 0, .power_up_ms_u16 = 220,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({.rx_len_u16 = 2, .at_u8 = 0, .mask_u8 = 0x80, .value_u8 = 0},
                                          {.rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0x02, .value_u8 = 0}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_PAUSE(220), SENSOR_READ_ONLY(2)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = max6675_decode,
};
