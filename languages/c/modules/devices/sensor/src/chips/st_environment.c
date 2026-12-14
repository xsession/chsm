/* ST pressure and humidity sensors. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* LPS22HB, pressure and temperature: 4096 LSB/hPa, 100 LSB/degC. */

static bool lps22hb_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)extend(le24(d), 24) / 4096.0f;
    v[1] = le16s(d + 3) / 100.0f;
    return true;
}

const sensor_chip_tst sensor_lps22hb_st = {
    .name_pc = "LPS22HB", .address_u8 = 0x5C, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xB1, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x11, 0x10), SENSOR_WRITE(0x10, 0x02)),          /* address increment; BDU, power down */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x11, 0x11), SENSOR_POLL(100, 0x03, 0x03, 0x27), /* one shot */
                                          SENSOR_READ(5, 0x28)),
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = lps22hb_decode,
};

/* HTS221, humidity and temperature, through its factory calibration 0x30-0x3F. */

static bool hts221_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    float h0 = cal[0] / 2.0f, h1 = cal[1] / 2.0f;
    float t0 = (float)(cal[2] | (cal[5] & 0x03) << 8) / 8.0f, t1 = (float)(cal[3] | (cal[5] & 0x0C) << 6) / 8.0f;
    int16_t h0_out = le16s(cal + 6), h1_out = le16s(cal + 10), t0_out = le16s(cal + 12), t1_out = le16s(cal + 14);

    if (h0_out == h1_out || t0_out == t1_out) return false;
    v[0] = h0 + (float)(le16s(d) - h0_out) * (h1 - h0) / (float)(h1_out - h0_out);
    v[1] = t0 + (float)(le16s(d + 2) - t0_out) * (t1 - t0) / (float)(t1_out - t0_out);
    if (v[0] < 0.0f) v[0] = 0.0f;
    if (v[0] > 100.0f) v[0] = 100.0f;
    return true;
}

const sensor_chip_tst sensor_hts221_st = {
    .name_pc = "HTS221", .address_u8 = 0x5F, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xBC, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_READ_CAL(16, 0xB0), SENSOR_WRITE(0x20, 0x84)),         /* power on, BDU, one shot */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x21, 0x01), SENSOR_POLL(100, 0x03, 0x03, 0x27), SENSOR_READ(4, 0xA8)),
    },
    .cal_size_u16 = 16, .data_size_u16 = 4,
    SENSOR_CHANNELS({"humidity", "%"}, {"temperature", "degC"}), .decode = hts221_decode,
};
