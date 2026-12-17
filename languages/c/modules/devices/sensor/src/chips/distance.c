/* Distance sensors of ams, Garmin and others; ST's are in st_distance.c. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * TMF8801, TMF8806: the measurement program in the chip's ROM, one measurement at a time with 400 000 pulses and without
 * a factory calibration. From 0x1E: what the result is, its number (0x20), reliability, distance, clock, state, temperature (0x33).
 */

static bool tmf880x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = le16(d + 4);
    return d[0] == 0x55 && (d[3] & 0x3F) != 0;
}

static bool tmf8806_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    v[1] = (int8_t)d[21];
    return tmf880x_decode(cal, d, v);
}

#define TMF_IDENTIFY(ID) SENSOR_STEPS(SENSOR_WRITE(0xE0, 0x01), SENSOR_POLL(100, 0x41, 0x41, 0xE0), \
    {SENSOR_TX(0xE3), .rx_len_u16 = 1, .mask_u8 = 0x3F, .value_u8 = (ID)})
#define TMF_CONFIGURE    SENSOR_STEPS(SENSOR_WRITE(0x02, 0xC0), SENSOR_POLL(100, 0xFF, 0xC0, 0x00), SENSOR_WRITE(0xE1, 0x01), SENSOR_WRITE(0xE2, 0x01))
#define TMF_MEASURE(LEN) SENSOR_STEPS( \
    SENSOR_WRITE(0x06, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x06, 0x00, 0x90, 0x01, 0x02), \
    SENSOR_POLL(200, 0x01, 0x01, 0xE1), SENSOR_READ(LEN, 0x1E), SENSOR_WRITE(0xE1, 0x01))

const sensor_chip_tst sensor_tmf8801_st = {
    .name_pc = "TMF8801", .address_u8 = 0x41, .power_up_ms_u16 = 5,
    .job_ast = {[SENSOR_IDENTIFY] = TMF_IDENTIFY(0x07), [SENSOR_CONFIGURE] = TMF_CONFIGURE, [SENSOR_MEASURE] = TMF_MEASURE(6)},
    .data_size_u16 = 6,
    SENSOR_CHANNELS({"distance", "mm"}), .decode = tmf880x_decode,
};

const sensor_chip_tst sensor_tmf8806_st = {
    .name_pc = "TMF8806", .address_u8 = 0x41, .power_up_ms_u16 = 5,
    .job_ast = {[SENSOR_IDENTIFY] = TMF_IDENTIFY(0x09), [SENSOR_CONFIGURE] = TMF_CONFIGURE, [SENSOR_MEASURE] = TMF_MEASURE(22)},
    .data_size_u16 = 22,
    SENSOR_CHANNELS({"distance", "mm"}, {"temperature", "degC"}), .decode = tmf8806_decode,
};

/* LIDAR-Lite v3: no identity; the settings that differ from its relatives are read instead. Bit 7 makes the address count up. */

static bool lidarlite_v3_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be16(d + 1);
    return (d[0] & 0x08) == 0;                                  /* bit 3 of the status: no peak found */
}

const sensor_chip_tst sensor_lidarlite_v3_st = {
    .name_pc = "LIDAR-Lite v3", .address_u8 = 0x62, .power_up_ms_u16 = 25,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(25, 0x00, 0x00), SENSOR_ID(0x80, 0x02), SENSOR_ID(0x05, 0x12)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(1, 0x02, 0x80), SENSOR_WRITE_WAIT(1, 0x04, 0x08), SENSOR_WRITE_WAIT(1, 0x1C, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(1, 0x00, 0x04), SENSOR_POLL(100, 0x01, 0x00, 0x01),
                                          SENSOR_READ(1, 0x01), SENSOR_READ(2, 0x8F)),
    },
    .data_size_u16 = 3,
    SENSOR_CHANNELS({"distance", "cm"}), .decode = lidarlite_v3_decode,
};

/* LIDAR-Lite v4: no identity either. The distance has its low byte first here; 1 cm means that nothing was found. */

static bool lidarlite_v4_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = le16(d);
    v[1] = (int8_t)d[2];
    return le16(d) > 1;
}

const sensor_chip_tst sensor_lidarlite_v4_st = {
    .name_pc = "LIDAR-Lite v4", .address_u8 = 0x62, .power_up_ms_u16 = 25,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_POLL(100, 0x01, 0x00, 0x01)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(1, 0x05, 0xFF), SENSOR_WRITE_WAIT(1, 0xE5, 0x08), SENSOR_WRITE_WAIT(1, 0x1C, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(1, 0x00, 0x04), SENSOR_POLL(100, 0x01, 0x00, 0x01), SENSOR_READ(2, 0x10),
                                          SENSOR_READ(1, 0xE0)),
    },
    .data_size_u16 = 3,
    SENSOR_CHANNELS({"distance", "cm"}, {"temperature", "degC"}), .decode = lidarlite_v4_decode,
};

/* RCWL-1601 in its I2C mode (Adafruit 4742): no identity, um in three bytes. */

static bool rcwl1601_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = be24(d) / 1000.0f;
    return v[0] >= 20.0f && v[0] < 4500.0f;
}

const sensor_chip_tst sensor_rcwl1601_st = {
    .name_pc = "RCWL-1601", .address_u8 = 0x57, .power_up_ms_u16 = 50,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x01)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_PAUSE(120)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(120, 0x01), SENSOR_READ_ONLY(3)),
    },
    .data_size_u16 = 3,
    SENSOR_CHANNELS({"distance", "mm"}), .decode = rcwl1601_decode,
};
