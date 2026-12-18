/* onsemi LC709203F fuel gauge at 0x0B (data sheet; Adafruit LC709203F library): words low byte first with a CRC-8 (poly
   0x07, start 0) over 0x16, command, 0x17, low, high on a read and 0x16, command, low, high on a write. Configured with
   the writes the Adafruit library's begin() makes: power mode 1 (operational), APA 0x10, parameter 1, status bit 1
   (temperature from the thermistor). Measures 09 voltage, 0D RSOC, 0F ITE and 08 temperature (0.1 K); decode checks each answer's CRC. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool lc709203f_crc_ok(uint8_t command, const uint8_t *d)
{
    const uint8_t frame[5] = {0x16, command, 0x17, d[0], d[1]};
    return sensor_crc8(frame, 5, 0x07, 0x00) == d[2];
}

static bool lc709203f_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!lc709203f_crc_ok(0x09, d) || !lc709203f_crc_ok(0x0D, d + 3) || !lc709203f_crc_ok(0x0F, d + 6) ||
        !lc709203f_crc_ok(0x08, d + 9)) return false;
    v[0] = le16(d) / 1000.0f;
    v[1] = le16(d + 6) / 10.0f;
    v[2] = le16(d + 9) / 10.0f - 273.15f;
    return true;
}

/* The last byte of each write is its CRC-8 over 16, command, low, high. */
const sensor_chip_tst sensor_lc709203f_st = {
    .name_pc = "LC709203F", .address_u8 = 0x0B, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x15, 0x01, 0x00, 0x64), SENSOR_WRITE(0x0B, 0x10, 0x00, 0xA8),
                                          SENSOR_WRITE(0x12, 0x01, 0x00, 0x72), SENSOR_WRITE(0x16, 0x01, 0x00, 0xD9)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(3, 0x09), SENSOR_READ(3, 0x0D), SENSOR_READ(3, 0x0F), SENSOR_READ(3, 0x08)),
    },
    .data_size_u16 = 12, SENSOR_CHANNELS({"voltage", "V"}, {"charge", "%"}, {"temperature", "degC"}), .decode = lc709203f_decode,
};
