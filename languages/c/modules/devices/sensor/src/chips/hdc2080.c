/* Texas Instruments HDC2080 and HDC2010 humidity and temperature (data sheets SNAS678C, SNAS693D; Linux hdc2010.c).
   Device ID 0x07D0 at FE-FF (low byte D0 first), manufacturer 0x5449 at FC-FD. A measurement: MEAS_TRIG (0x0F bit 0), then
   wait (14 bits: 610 + 660 us typical; 2 ms is enough here) and poll DRDY (0x04 bit 7); outputs low byte first. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool hdc2080_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = le16(d) * (165.0f / 65536.0f) - 40.5f;
    v[1] = le16(d + 2) * (100.0f / 65536.0f);
    return true;
}

static bool hdc2010_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = le16(d) * (165.0f / 65536.0f) - 40.0f;
    v[1] = le16(d + 2) * (100.0f / 65536.0f);
    return true;
}

#define HDC20X0_JOBS \
    .address_u8 = 0x40, .power_up_ms_u16 = 3, \
    .job_ast = { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x07, 0xFF), SENSOR_ID(0xD0, 0xFE)), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x0E, 0x80), SENSOR_WRITE(0x0F, 0x00)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE_WAIT(2, 0x0F, 0x01), SENSOR_POLL(10, 0x80, 0x80, 0x04), SENSOR_READ(4, 0x00)), \
    }, \
    .data_size_u16 = 4, SENSOR_CHANNELS({"temperature", "degC"}, {"humidity", "%"})

const sensor_chip_tst sensor_hdc2080_st = {
    .name_pc = "HDC2080", HDC20X0_JOBS, .decode = hdc2080_decode,
};

const sensor_chip_tst sensor_hdc2010_st = {
    .name_pc = "HDC2010", HDC20X0_JOBS, .decode = hdc2010_decode,
};
