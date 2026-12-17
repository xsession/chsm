/* Panasonic: AMG8833 Grid-EYE 8x8 infrared array. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* AMG8833: 10 frames/s; the mean, smallest and largest of the 64 pixels (0.25 degC) and the thermistor (0.0625 degC). */

static bool amg8833_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    float sum = 0.0f, low = 1000.0f, high = -1000.0f;
    uint16_t thermistor = le16(d);
    (void)cal;
    for (int i = 0; i < 64; i++) {
        uint16_t raw = le16(d + 2 + 2 * i) & 0xFFF;
        if (raw == 0xFFF) return false;
        float t = (float)extend(raw, 12) * 0.25f;
        sum += t;
        if (t < low) low = t;
        if (t > high) high = t;
    }
    v[0] = sum / 64.0f;
    v[1] = low;
    v[2] = high;
    v[3] = (float)(thermistor & 0x7FF) * ((thermistor & 0x800) ? -0.0625f : 0.0625f);
    return true;
}

const sensor_chip_tst sensor_amg8833_st = {
    .name_pc = "AMG8833", .address_u8 = 0x69, .power_up_ms_u16 = 50,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x02), .rx_len_u16 = 1, .mask_u8 = 0xFE, .value_u8 = 0x00}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x00), SENSOR_WRITE(0x01, 0x3F), SENSOR_WRITE_WAIT(120, 0x02, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x0E), SENSOR_READ(128, 0x80)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x10)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(50, 0x00, 0x00), SENSOR_WRITE(0x01, 0x30), SENSOR_PAUSE(100)),
    },
    .data_size_u16 = 130,
    SENSOR_CHANNELS({"object_temperature", "degC"}, {"smallest", "degC"}, {"largest", "degC"}, {"ambient_temperature", "degC"}),
    .decode = amg8833_decode,
};
