/* ST pressure sensors with 24-bit results beside the LPS22HB. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* LPS25HB: 4096 LSB/hPa, 42.5 degC + value / 480. Bit 7 of a register's address lets it move on. */

static bool lps25hb_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)extend(le24(d), 24) / 4096.0f;
    v[1] = 42.5f + le16s(d + 3) / 480.0f;
    return true;
}

const sensor_chip_tst sensor_lps25hb_st = {
    .name_pc = "LPS25HB", .address_u8 = 0x5C, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xBD, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x20, 0x84)),                                    /* on, one shot, BDU */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x21, 0x01), SENSOR_POLL(150, 0x03, 0x03, 0x27), SENSOR_READ(5, 0xA8)),
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = lps25hb_decode,
};

/* LPS33HW and LPS35HW, the ones for water: 4096 LSB/hPa, 100 LSB/degC. */

static bool lps33hw_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)extend(le24(d), 24) / 4096.0f;
    v[1] = le16s(d + 3) / 100.0f;
    return true;
}

#define LPS33HW_JOBS {                                                                                                          \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xB1, 0x0F)),                                                               \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x11, 0x10), SENSOR_WRITE(0x10, 0x02)),  /* address increment; BDU */    \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x11, 0x11), SENSOR_POLL(100, 0x03, 0x03, 0x27), SENSOR_READ(5, 0x28)),  \
    }

const sensor_chip_tst sensor_lps33hw_st = {
    .name_pc = "LPS33HW", .address_u8 = 0x5C, .power_up_ms_u16 = 5, .job_ast = LPS33HW_JOBS,
    .data_size_u16 = 5, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = lps33hw_decode,
};

const sensor_chip_tst sensor_lps35hw_st = {
    .name_pc = "LPS35HW", .address_u8 = 0x5C, .power_up_ms_u16 = 5, .job_ast = LPS33HW_JOBS,
    .data_size_u16 = 5, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = lps33hw_decode,
};

/* LPS28DFW in its wide range, to 4060 hPa: 2048 LSB/hPa, 100 LSB/degC. */

static bool lps28dfw_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)extend(le24(d), 24) / 2048.0f;
    v[1] = le16s(d + 3) / 100.0f;
    return true;
}

const sensor_chip_tst sensor_lps28dfw_st = {
    .name_pc = "LPS28DFW", .address_u8 = 0x5C, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xB4, 0x0F)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x10, 0x03)),                                    /* one shot, average of 32 */
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x11, 0x49), SENSOR_POLL(100, 0x03, 0x03, 0x27), /* range, BDU, start */
                                          SENSOR_READ(5, 0x28)),
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"pressure", "hPa"}, {"temperature", "degC"}), .decode = lps28dfw_decode,
};
