/* Pulse oximeters. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * MAX30100: SpO2 mode, 100 samples a second of 16 bits, 27.1 mA in both LEDs. A measurement empties the FIFO, waits for
 * it to fill (16 samples, the 17th is dropped) and gives the mean of the 16, then reads the die temperature.
 */

static bool max30100_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    uint32_t ir = 0, red = 0;

    (void)cal;
    for (uint8_t i = 0; i < 16; i++) {
        ir += be16(d + 4 * i);
        red += be16(d + 4 * i + 2);
    }
    v[0] = red / 16.0f;
    v[1] = ir / 16.0f;
    v[2] = (int8_t)d[64] + (d[65] & 0x0F) / 16.0f;
    return ir != 0;
}

const sensor_chip_tst sensor_max30100_st = {
    .name_pc = "MAX30100", .address_u8 = 0x57, .power_up_ms_u16 = 2,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x11, 0xFF)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x06, 0x40), SENSOR_POLL(10, 0x40, 0x00, 0x06), SENSOR_WRITE(0x07, 0x47),
                                          SENSOR_WRITE(0x09, 0x88), SENSOR_WRITE(0x06, 0x03)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(175, 0x02, 0x00, 0x00, 0x00), SENSOR_READ(64, 0x05),
                                          SENSOR_WRITE(0x06, 0x0B), SENSOR_POLL(50, 0x08, 0x00, 0x06), SENSOR_READ(2, 0x16)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x06, 0x83)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x06, 0x03)),
    },
    .data_size_u16 = 66,
    SENSOR_CHANNELS({"red", ""}, {"ir", ""}, {"temperature", "degC"}), .decode = max30100_decode,
};
