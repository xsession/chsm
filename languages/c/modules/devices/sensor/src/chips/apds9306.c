/* Broadcom APDS-9306 ambient light (data sheet AV02-4755EN; Linux apds9306.c): PART_ID 0x06 = 0xB1 (0xB3 for the -065).
   Linux's start: ALS_EN, then 100 ms / 18 bits, 100 ms rate, gain 3. Then poll ALS data status (MAIN_STATUS bit 3) and read
   20 bits low byte first from 0x0D. lux = counts * 16.326432 / 3 / 32. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool apds9306_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (le24(d) & 0xFFFFF) * (16.326432f / 3.0f / 32.0f);
    return true;
}

const sensor_chip_tst sensor_apds9306_st = {
    .name_pc = "APDS9306", .address_u8 = 0x52, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xB1, 0x06)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x04, 0x22), SENSOR_WRITE(0x05, 0x01), SENSOR_WRITE(0x19, 0x10), SENSOR_WRITE_WAIT(5, 0x00, 0x02)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(250, 0x08, 0x08, 0x07), SENSOR_READ(3, 0x0D)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(5, 0x00, 0x02)),
    },
    .data_size_u16 = 3, SENSOR_CHANNELS({"illuminance", "lx"}), .decode = apds9306_decode,
};
