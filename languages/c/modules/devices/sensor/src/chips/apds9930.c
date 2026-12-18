/* Broadcom (Avago) APDS-9930 ambient light and proximity sensor. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* A command byte comes first: 0x80 | register reads or writes it again and again, 0xA0 | register goes on to the next ones.
   ID (0x12) is 0x39 (0x30 for the APDS-9931). Set up as the APDS9930 library's defaults: ATIME 0xED (19 x 2.73 ms),
   PTIME and WTIME 0xFF, PPULSE 8, CONTROL 0x20 (100 mA, CH1 diode, gains 1x), then ENABLE = PON | AEN | PEN.
   STATUS (0x13) bit 0 is AVALID; CH0, CH1 and PDATA follow, low byte first.
   Lux = max(CH0 - 1.862 CH1, 0.746 CH0 - 1.291 CH1) x GA (0.49) x DF (52) / (ALSIT x AGAIN). */

#define APDS9930_ALSIT_MS   (2.73f * 19.0f)

static bool apds9930_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    float ch0, ch1, a, b;
    (void)cal;
    if ((d[0] & 0x03) != 0x03) return false;
    ch0 = (float)le16(d + 1);
    ch1 = (float)le16(d + 3);
    a = ch0 - 1.862f * ch1;
    b = 0.746f * ch0 - 1.291f * ch1;
    if (b > a) a = b;
    if (a < 0.0f) a = 0.0f;
    v[0] = a * 0.49f * 52.0f / APDS9930_ALSIT_MS;
    v[1] = (float)le16(d + 5);
    return true;
}

const sensor_chip_tst sensor_apds9930_st = {
    .name_pc = "APDS9930", .address_u8 = 0x39, .power_up_ms_u16 = 6,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID2(0x39, 0x30, 0xA0 | 0x12)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0xA0, 0x00), SENSOR_WRITE(0xA1, 0xED, 0xFF, 0xFF), SENSOR_WRITE(0xAE, 0x08, 0x20),
                                          SENSOR_WRITE(0xAC, 0x00), SENSOR_WRITE_WAIT(60, 0xA0, 0x07)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(7, 0xA0 | 0x13)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0xA0, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(60, 0xA0, 0x07)),
    },
    .data_size_u16 = 7, SENSOR_CHANNELS({"illuminance", "lx"}, {"proximity", "counts"}), .decode = apds9930_decode,
};
