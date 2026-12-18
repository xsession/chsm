/* Texas Instruments TMP1075 temperature sensor (data sheet SBOS854F, Linux hwmon/lm75.c). */
#include "sensor_chips.h"
#include "sensor_math.h"

/* TEMP (0x00): 12 bits two's complement in bits 15..4, 0.0625 degC. DIEID (0x0F) reads 0x7500. CFGR (0x01) resets to
   0x00FF: continuous, 27.5 ms; shutdown is bit 8, which is bit 0 of the high byte. */

static bool tmp1075_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)(be16s(d) >> 4) * 0.0625f;
    return true;
}

const sensor_chip_tst sensor_tmp1075_st = {
    .name_pc = "TMP1075", .address_u8 = 0x48, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x75, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(30, 0x01, 0x00, 0xFF)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x01, 0xFF)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(30, 0x01, 0x00, 0xFF)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"temperature", "degC"}), .decode = tmp1075_decode,
};
