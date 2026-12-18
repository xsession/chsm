/* iSentek IST8310 magnetometer (PX4 IST8310, ArduPilot AP_Compass_IST8310): WAI 0x00 = 0x10. Soft reset (CNTL2 SRST, wait
   until it clears), AVGCNTL 0x24, PDCNTL 0xC0 as both drivers set them; a single measurement (CNTL1 0x01), DRDY (STAT1 bit 0),
   then 6 bytes low byte first from 0x03: 0.3 uT per LSB (ArduPilot's scale, CNTL3 left at 0). */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool ist8310_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = le16s(d + 2 * i) * 0.3f;
    return true;
}

const sensor_chip_tst sensor_ist8310_st = {
    .name_pc = "IST8310", .address_u8 = 0x0E, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x10, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x0B, 0x01), SENSOR_POLL(50, 0x01, 0x00, 0x0B), SENSOR_WRITE(0x41, 0x24),
                                          SENSOR_WRITE(0x42, 0xC0)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x0A, 0x01), SENSOR_POLL(20, 0x01, 0x01, 0x02), SENSOR_READ(6, 0x03)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"magnetic_field_x", "uT"}, {"magnetic_field_y", "uT"}, {"magnetic_field_z", "uT"}),
    .decode = ist8310_decode,
};
