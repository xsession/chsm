/* Analog Devices ADXL362 accelerometer, SPI mode 0 (Zephyr adxl362, ADI no-OS, annem/ADXL362): 0x0A write, 0x0B read.
   PARTID 0x02 = 0xF2. Soft reset (0x52 to 0x1F), +-8 g and 100 Hz (FILTER_CTL 0x83), measure (POWER_CTL 0x02); wait for
   DATA_RDY (STATUS bit 0), then X, Y, Z and temperature, 12 bits low byte first from 0x0E. 4 mg per LSB at +-8 g
   (ADI no-OS; Zephyr has 235 LSB/g there). Temperature (raw - 350) * 0.065 + 25 (Zephyr). */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool adxl362_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = le16s(d + 2 * i) * 0.004f;
    v[3] = (le16s(d + 6) - 350) * 0.065f + 25.0f;
    return true;
}

const sensor_chip_tst sensor_adxl362_st = {
    .name_pc = "ADXL362", .address_u8 = 0, .spi_mode_u8 = 0, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xAD, 0x0B, 0x00), SENSOR_ID(0xF2, 0x0B, 0x02)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x0A, 0x1F, 0x52), SENSOR_WRITE(0x0A, 0x2C, 0x83), SENSOR_WRITE(0x0A, 0x2D, 0x02)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x01, 0x01, 0x0B, 0x0B), SENSOR_READ(8, 0x0B, 0x0E)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x0A, 0x2D, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(20, 0x0A, 0x2D, 0x02)),
    },
    .data_size_u16 = 8,
    SENSOR_CHANNELS({"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}, {"temperature", "degC"}),
    .decode = adxl362_decode,
};
