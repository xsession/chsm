/* Magnetometers, Hall sensors and magnetic angle sensors of QST, Honeywell, Melexis, MEMSIC, TI and ams. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define MAGNETIC_FIELD  {"magnetic_field_x", "uT"}, {"magnetic_field_y", "uT"}, {"magnetic_field_z", "uT"}

/* QMC5883P: +-8 G (3750 LSB/G), 100 Hz, set and reset on. */

static bool qmc5883p_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (d[6] & 0x02) return false;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) * (100.0f / 3750.0f);
    return true;
}

const sensor_chip_tst sensor_qmc5883p_st = {
    .name_pc = "QMC5883P", .address_u8 = 0x2C, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x80, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x0B, 0x08), SENSOR_WRITE(0x0A, 0x09)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x01, 0x01, 0x09), SENSOR_READ(6, 0x01), SENSOR_READ(1, 0x09)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x0A, 0x00)),
    },
    .data_size_u16 = 7,
    SENSOR_CHANNELS(MAGNETIC_FIELD), .decode = qmc5883p_decode,
};

/* QMC5883L: +-8 G (3000 LSB/G), 100 Hz. Its identity register always reads 0xFF. */

static bool qmc5883l_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 2 * i) * (100.0f / 3000.0f);
    return true;
}

const sensor_chip_tst sensor_qmc5883l_st = {
    .name_pc = "QMC5883L", .address_u8 = 0x0D, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0xFF, 0x0D)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x0B, 0x01), SENSOR_WRITE(0x09, 0x19)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(50, 0x01, 0x01, 0x06), SENSOR_READ(6, 0x00)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x09, 0x00)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS(MAGNETIC_FIELD), .decode = qmc5883l_decode,
};

/* HMC5883L: +-1.3 G (1090 LSB/G), 15 Hz, mean of eight; high byte first in the order X, Z, Y. -4096: out of range. */

static bool hmc5883l_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    int16_t x = be16s(d), z = be16s(d + 2), y = be16s(d + 4);
    if (x == -4096 || y == -4096 || z == -4096) return false;
    v[0] = (float)x * (100.0f / 1090.0f);
    v[1] = (float)y * (100.0f / 1090.0f);
    v[2] = (float)z * (100.0f / 1090.0f);
    return true;
}

const sensor_chip_tst sensor_hmc5883l_st = {
    .name_pc = "HMC5883L", .address_u8 = 0x1E, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x48, 0x0A), SENSOR_ID(0x34, 0x0B), SENSOR_ID(0x33, 0x0C)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x70), SENSOR_WRITE(0x01, 0x20), SENSOR_WRITE(0x02, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(200, 0x01, 0x01, 0x09), SENSOR_READ(6, 0x03)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x02, 0x03)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS(MAGNETIC_FIELD), .decode = hmc5883l_decode,
};

/* MLX90393: one measurement at a time, gain 1 (GAIN_SEL 7, HALLCONF 0xC), RES 0, OSR 2, DIG_FILT 5: 0.150 uT/LSB in X and
   Y, 0.242 in Z, 27 ms for three axes and less than 1 ms for the temperature. Every command is answered with a status,
   whose bit 2 tells the reset and bit 4 an error. */

#define MLX90393_COMMAND(...)       {SENSOR_TX(__VA_ARGS__), .rx_len_u16 = 1, .mask_u8 = 0x10, .value_u8 = 0x00}

static bool mlx90393_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (d[0] & 0x10) return false;
    v[0] = (float)be16s(d + 3) * 0.150f;
    v[1] = (float)be16s(d + 5) * 0.150f;
    v[2] = (float)be16s(d + 7) * 0.242f;
    v[3] = ((float)be16(d + 1) - 46244.0f) / 45.2f + 25.0f;
    return true;
}

const sensor_chip_tst sensor_mlx90393_st = {
    .name_pc = "MLX90393", .address_u8 = 0x0C, .power_up_ms_u16 = 5,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(MLX90393_COMMAND(0x80), SENSOR_WRITE_WAIT(5, 0xF0),
                                          {.rx_len_u16 = 1, .mask_u8 = 0x14, .value_u8 = 0x04}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(MLX90393_COMMAND(0x60, 0x00, 0x7C, 0x00), MLX90393_COMMAND(0x60, 0x00, 0x00, 0x04),
                                          MLX90393_COMMAND(0x60, 0x00, 0x16, 0x08)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(MLX90393_COMMAND(0x3F), SENSOR_PAUSE(36), SENSOR_READ(9, 0x4F)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(MLX90393_COMMAND(0x80)),
    },
    .data_size_u16 = 9,
    SENSOR_CHANNELS(MAGNETIC_FIELD, {"temperature", "degC"}), .decode = mlx90393_decode,
};

/* MMC5603: one measurement at a time after SET: 20 bits around 2^19, 16384 LSB/G; temperature 0.8 degC/LSB from -75 degC. */

static bool mmc5603_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) {
        int32_t raw = (int32_t)((uint32_t)be16(d + 2 * i) << 4 | d[6 + i] >> 4) - 524288;
        v[i] = (float)raw * (100.0f / 16384.0f);
    }
    v[3] = (float)d[9] * 0.8f - 75.0f;
    return true;
}

const sensor_chip_tst sensor_mmc5603_st = {
    .name_pc = "MMC5603", .address_u8 = 0x30, .power_up_ms_u16 = 20,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x10, 0x39)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(20, 0x1C, 0x80), SENSOR_WRITE_WAIT(1, 0x1B, 0x08)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x1B, 0x01), SENSOR_POLL(30, 0x40, 0x40, 0x18), SENSOR_READ(9, 0x00),
                                          SENSOR_WRITE(0x1B, 0x02), SENSOR_POLL(30, 0x80, 0x80, 0x18), SENSOR_READ(1, 0x09)),
    },
    .data_size_u16 = 10,
    SENSOR_CHANNELS(MAGNETIC_FIELD, {"temperature", "degC"}), .decode = mmc5603_decode,
};

/* TMAG5273: continuous, the mean of 32 samples, wide range: +-80 mT in the A1, +-266 mT in the A2, whose identities differ.
   Temperature and the three axes are eight bytes from 0x10, high byte first. */

static void tmag5273_values(const uint8_t *d, float range, float *v)
{
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)be16s(d + 2 + 2 * i) * (range * 1000.0f / 32768.0f);
    v[3] = ((float)be16s(d) - 17508.0f) / 60.1f + 25.0f;
}

static bool tmag5273a1_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    tmag5273_values(d, 80.0f, v);
    return true;
}

static bool tmag5273a2_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    tmag5273_values(d, 266.0f, v);
    return true;
}

#define TMAG5273_JOBS(VERSION) \
    { \
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x49, 0x0E), SENSOR_ID(0x54, 0x0F), \
                                          {SENSOR_TX(0x0D), .rx_len_u16 = 1, .mask_u8 = 0x03, .value_u8 = (VERSION)}), \
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x14), SENSOR_WRITE(0x02, 0x70), SENSOR_WRITE(0x03, 0x03), \
                                          SENSOR_WRITE(0x07, 0x01), SENSOR_WRITE(0x01, 0x12)), \
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_POLL(20, 0x01, 0x01, 0x18), SENSOR_READ(8, 0x10)), \
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x01)), \
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x01, 0x12)), \
    }

const sensor_chip_tst sensor_tmag5273a1_st = {
    .name_pc = "TMAG5273A1", .address_u8 = 0x35, .power_up_ms_u16 = 5, .job_ast = TMAG5273_JOBS(1), .data_size_u16 = 8,
    SENSOR_CHANNELS(MAGNETIC_FIELD, {"temperature", "degC"}), .decode = tmag5273a1_decode,
};

const sensor_chip_tst sensor_tmag5273a2_st = {
    .name_pc = "TMAG5273A2", .address_u8 = 0x35, .power_up_ms_u16 = 5, .job_ast = TMAG5273_JOBS(2), .data_size_u16 = 8,
    SENSOR_CHANNELS(MAGNETIC_FIELD, {"temperature", "degC"}), .decode = tmag5273a2_decode,
};

/* AS5600: the angle after ZPOS, MPOS and MANG, 4096 steps a turn. Nothing identifies the chip; its answer does. Without a
   magnet (STATUS bit 5) there is no angle. */

static bool as5600_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (!(d[0] & 0x20)) return false;
    v[0] = (float)(be16(d + 1) & 0x0FFF) * (360.0f / 4096.0f);
    v[1] = (float)d[3];
    v[2] = (float)(be16(d + 4) & 0x0FFF);
    return true;
}

const sensor_chip_tst sensor_as5600_st = {
    .name_pc = "AS5600", .address_u8 = 0x36, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x0B), .rx_len_u16 = 1}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(1, 0x0B), SENSOR_READ(2, 0x0E), SENSOR_READ(1, 0x1A), SENSOR_READ(2, 0x1B)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS({"angle", "deg"}, {"agc", "LSB"}, {"magnitude", "LSB"}), .decode = as5600_decode,
};
