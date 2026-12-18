/* Maxim MAX30101 (SparkFun MAX3010x library, Linux max30102.c, Zephyr max30101): PART_ID 0xFF = 0x15. Reset (MODE bit 6,
   clears itself), rollover, SpO2 mode (red and IR), 100 Hz, 411 us (18 bits), ADC range 4096; LED currents 0x1F. A
   measurement empties the FIFO (pointers to 0), waits for one sample and reads red and IR (3 bytes each, 18 bits), then the
   die temperature (TEMP_EN, DIE_TEMP_RDY, TINT + TFRAC / 16). */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool max30101_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)(be24(d) & 0x3FFFF);
    v[1] = (float)(be24(d + 3) & 0x3FFFF);
    v[2] = (int8_t)d[6] + (d[7] & 0x0F) * 0.0625f;
    return true;
}

const sensor_chip_tst sensor_max30101_st = {
    .name_pc = "MAX30101", .address_u8 = 0x57, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x15, 0xFF)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x09, 0x40), SENSOR_POLL(100, 0x40, 0x00, 0x09), SENSOR_WRITE(0x08, 0x10),
                                          SENSOR_WRITE(0x0A, 0x27), SENSOR_WRITE(0x0C, 0x1F, 0x1F), SENSOR_WRITE(0x09, 0x03)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(25, 0x04, 0x00, 0x00, 0x00), SENSOR_READ(6, 0x07),
                                          SENSOR_WRITE(0x21, 0x01), SENSOR_POLL(100, 0x02, 0x02, 0x01), SENSOR_READ(2, 0x1F)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x09, 0x83)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x09, 0x03)),
    },
    .data_size_u16 = 8, SENSOR_CHANNELS({"red", "counts"}, {"infrared", "counts"}, {"temperature", "degC"}), .decode = max30101_decode,
};
