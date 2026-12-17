/* Air quality sensors of ams, ScioSense, Aosong and Plantower. */
#include "sensor_chips.h"
#include "sensor_math.h"

/*
 * CCS811: after its reset the boot loader runs; with a valid application (status 0x10) a write of 0xF4 alone starts it, and
 * the status has 0x80 too. Drive mode 1: every second. Result: eCO2, TVOC, status, error.
 */

static bool ccs811_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if ((d[4] & 0x01) != 0 || be16(d) < 400) return false;      /* an error, or nothing measured yet */
    v[0] = be16(d);
    v[1] = be16(d + 2);
    return true;
}

const sensor_chip_tst sensor_ccs811_st = {
    .name_pc = "CCS811", .address_u8 = 0x5A, .power_up_ms_u16 = 20,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x81, 0x20)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(20, 0xFF, 0x11, 0xE5, 0x72, 0x8A), SENSOR_POLL(50, 0x10, 0x10, 0x00),
                                          SENSOR_WRITE_WAIT(2, 0xF4), SENSOR_POLL(50, 0x90, 0x90, 0x00), SENSOR_WRITE(0x01, 0x10)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(6, 0x02)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x00)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x10)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"eco2", "ppm"}, {"tvoc", "ppb"}), .decode = ccs811_decode,
};

/*
 * ENS160 and ENS161 in standard mode. Status: bits 3:2 are 0 when the values are good, 1 in the 3 minutes of warm-up, 2 in
 * the first hour of a new chip, 3 without a valid output. Only 3 is refused: the others come with values.
 */

static bool ens160_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if ((d[0] & 0x80) == 0 || (d[0] & 0x0C) == 0x0C || le16(d + 4) < 400) return false;
    v[0] = le16(d + 2);
    v[1] = le16(d + 4);
    v[2] = d[1] & 0x07;
    return true;
}

#define ENS160_JOBS(ID) {                                                                                                       \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(ID, 0x00), SENSOR_ID(0x01, 0x01)),                                          \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x10, 0xF0), SENSOR_WRITE_WAIT(10, 0x10, 0x01),                 \
                                          SENSOR_WRITE_WAIT(10, 0x10, 0x02)),                                                   \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(6, 0x20)),                                                                \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x10, 0x00)),                                                            \
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE_WAIT(10, 0x10, 0x01), SENSOR_WRITE_WAIT(10, 0x10, 0x02)),                \
    }

const sensor_chip_tst sensor_ens160_st = {
    .name_pc = "ENS160", .address_u8 = 0x53, .power_up_ms_u16 = 10, .job_ast = ENS160_JOBS(0x60), .data_size_u16 = 6,
    SENSOR_CHANNELS({"tvoc", "ppb"}, {"eco2", "ppm"}, {"aqi", "index"}), .decode = ens160_decode,
};

const sensor_chip_tst sensor_ens161_st = {
    .name_pc = "ENS161", .address_u8 = 0x53, .power_up_ms_u16 = 10, .job_ast = ENS160_JOBS(0x61), .data_size_u16 = 6,
    SENSOR_CHANNELS({"tvoc", "ppb"}, {"eco2", "ppm"}, {"aqi", "index"}), .decode = ens160_decode,
};

/*
 * AGS02MA: at most 30 kHz on the bus, and at most one reading in 1.5 s, or it never gets ready. It has no identity, so the
 * checksum of its version register is what tells it is there. Right after 120 s of pre-heating.
 */

static bool ags02ma_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (sensor_crc8(d, 4, 0x31, 0xFF) != d[4] || (d[0] & 0x01) != 0) return false;
    v[0] = (float)be24(d + 1);
    return true;
}

const sensor_chip_tst sensor_ags02ma_st = {
    .name_pc = "AGS02MA", .address_u8 = 0x1A, .power_up_ms_u16 = 2000,
    .job_ast = {
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(30, 0x00), SENSOR_READ_ONLY(5)),
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"tvoc", "ppb"}), .decode = ags02ma_decode,
};

/* PMSA003I: a frame of 32 bytes with a sum. Concentrations in the atmosphere; particles in 0.1 l from a size in 0.1 um on. */

static bool pmsa003i_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    uint16_t sum = 0;

    (void)cal;
    for (uint8_t i = 0; i < 30; i++) sum = (uint16_t)(sum + d[i]);
    if (be16(d) != 0x424D || sum != be16(d + 30)) return false;
    for (uint8_t i = 0; i < 9; i++) v[i] = be16(d + 10 + 2 * i);
    return true;
}

const sensor_chip_tst sensor_pmsa003i_st = {
    .name_pc = "PMSA003I", .address_u8 = 0x12, .power_up_ms_u16 = 1000,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x42, 0x00), SENSOR_ID(0x4D, 0x01)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(32, 0x00)),
    },
    .data_size_u16 = 32,
    SENSOR_CHANNELS({"pm1", "ug/m3"}, {"pm25", "ug/m3"}, {"pm10", "ug/m3"}, {"particles03", "/0.1l"}, {"particles05", "/0.1l"},
                    {"particles10", "/0.1l"}, {"particles25", "/0.1l"}, {"particles50", "/0.1l"}, {"particles100", "/0.1l"}),
    .decode = pmsa003i_decode,
};
