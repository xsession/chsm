/* Analog Devices ADE7953 single-phase energy meter on I2C (address 0x38), from the data sheet Rev. B (I2C interface: a
   16-bit register address, then data MSB first; 32-bit registers at 0x3xx; full-scale rms code 9032007 for 500 mV peak at
   PGA gain 1; Period = 223 kHz / f - 1; ANGLE_x in 223 kHz periods; power-up: write 0xAD to 0xFE, then 0x30 to 0x120).
   The part has no ID register: the check reads the high byte of CONFIG (0x102, 0x8004 after reset). Measure reads VRMS
   (0x31C), IRMSA (0x31A), IRMSB (0x31B), ANGLE_A (0x10C), ANGLE_B (0x10D) and Period (0x10E). The voltages are the rms
   voltages at the input pins. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define ADE7953_FS_RMS_V        0.35355339f                 /* 500 mV peak sine */
#define ADE7953_FS_CODE         9032007.0f
#define ADE7953_CLOCK_HZ        223000.0f

static float ade7953_u32(const uint8_t *d)
{
    return (float)((uint32_t)d[0] << 24 | (uint32_t)d[1] << 16 | (uint32_t)d[2] << 8 | d[3]);
}

static bool ade7953_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++)
    {
        v[i] = ade7953_u32(d + 4 * i) * (ADE7953_FS_RMS_V / ADE7953_FS_CODE);   /* voltage, current A, current B */
    }
    float hz = ADE7953_CLOCK_HZ / ((float)be16(d + 16) + 1.0f);
    v[3] = (float)be16s(d + 12) * 360.0f * hz / ADE7953_CLOCK_HZ;
    v[4] = (float)be16s(d + 14) * 360.0f * hz / ADE7953_CLOCK_HZ;
    v[5] = hz;
    return true;
}

const sensor_chip_tst sensor_ade7953_st = {
    .name_pc = "ADE7953", .address_u8 = 0x38, .power_up_ms_u16 = 100,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x80, 0x01, 0x02)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0xFE, 0xAD), SENSOR_WRITE(0x01, 0x20, 0x00, 0x30)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(4, 0x03, 0x1C), SENSOR_READ(4, 0x03, 0x1A), SENSOR_READ(4, 0x03, 0x1B),
                                          SENSOR_READ(2, 0x01, 0x0C), SENSOR_READ(2, 0x01, 0x0D), SENSOR_READ(2, 0x01, 0x0E)),
    },
    .data_size_u16 = 18,
    SENSOR_CHANNELS({"voltage", "V"}, {"current_a", "V"}, {"current_b", "V"},
                    {"angle_a", "deg"}, {"angle_b", "deg"}, {"frequency", "Hz"}),
    .decode = ade7953_decode,
};
