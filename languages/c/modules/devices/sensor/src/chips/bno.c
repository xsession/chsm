/* Bosch's and CEVA's orientation sensors, which do the fusion themselves. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* BNO055 in NDOF mode: Euler angles (16 LSB/deg: heading, roll, pitch), quaternion (2^14), linear acceleration (100 LSB
   per m/s^2), angular rate (16 LSB per deg/s), temperature (1 degC) and the calibration status, 34 bytes from 0x14, low
   byte first. Windows orientation (UNIT_SEL 0). It answers 650 ms after power-on. */

#define STANDARD_GRAVITY    9.80665f

static bool bno055_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 3; i++) v[i] = (float)le16s(d + 6 + 2 * i) / 16.0f;
    for (uint8_t i = 0; i < 4; i++) v[3 + i] = (float)le16s(d + 12 + 2 * i) / 16384.0f;
    for (uint8_t i = 0; i < 3; i++) {
        v[7 + i] = (float)le16s(d + 20 + 2 * i) / (100.0f * STANDARD_GRAVITY);
        v[10 + i] = (float)le16s(d + 2 * i) / 16.0f;
    }
    v[13] = (float)(int8_t)d[32];
    v[14] = (float)d[33];
    return true;
}

const sensor_chip_tst sensor_bno055_st = {
    .name_pc = "BNO055", .address_u8 = 0x28, .power_up_ms_u16 = 700,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x07, 0x00), SENSOR_ID(0xA0, 0x00)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE_WAIT(25, 0x3D, 0x00), SENSOR_WRITE(0x3E, 0x00), SENSOR_WRITE(0x3B, 0x00),
                                          SENSOR_WRITE(0x3F, 0x00), SENSOR_WRITE_WAIT(20, 0x3D, 0x0C)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(34, 0x14)),
        [SENSOR_SLEEP]     = SENSOR_STEPS(SENSOR_WRITE_WAIT(25, 0x3D, 0x00), SENSOR_WRITE(0x3E, 0x02)),
        [SENSOR_WAKE]      = SENSOR_STEPS(SENSOR_WRITE(0x3E, 0x00), SENSOR_WRITE_WAIT(20, 0x3D, 0x0C)),
    },
    .data_size_u16 = 34,
    SENSOR_CHANNELS({"heading", "deg"}, {"roll", "deg"}, {"pitch", "deg"},
                    {"quaternion_w", ""}, {"quaternion_x", ""}, {"quaternion_y", ""}, {"quaternion_z", ""},
                    {"linear_acceleration_x", "g"}, {"linear_acceleration_y", "g"}, {"linear_acceleration_z", "g"},
                    {"angular_rate_x", "deg/s"}, {"angular_rate_y", "deg/s"}, {"angular_rate_z", "deg/s"},
                    {"temperature", "degC"}, {"calibration", ""}),
    .decode = bno055_decode,
};

/* BNO085 (and BNO080) over SHTP. A transfer is a header of four bytes (length with the header, bit 15 for a
   continuation; channel; sequence number) and its cargo. After a soft reset (channel 1: 1) the hub sends its
   advertisement, reset complete and an initialize response, which are read and dropped; the product ID response (0xF8)
   identifies it. Rotation vector (0x05, Q14) and accelerometer (0x01, Q8 m/s^2) every 100 ms. A read of 40 bytes takes
   one cargo of up to 36 bytes; eight of them are read and the last reports in them count. */

#define BNO08X_SKIP             {.rx_len_u16 = 40}
#define BNO08X_SKIP4            BNO08X_SKIP, BNO08X_SKIP, BNO08X_SKIP, BNO08X_SKIP
#define BNO08X_SLOT             40U
#define BNO08X_SLOTS            8U
#define BNO08X_FEATURE(ID)      SENSOR_WRITE(21, 0, 2, 0, 0xFD, (ID), 0, 0, 0, 0xA0, 0x86, 0x01, 0x00, 0, 0, 0, 0, 0, 0, 0, 0)

static const float pi_f = 3.14159265f;

/* atan of 0 <= z <= 1: the series after one halving of the angle, error below 1e-6 */
static float bno08x_atan01(float z)
{
    bool reduced = z > 0.41421356f;
    if (reduced) z = (z - 1.0f) / (z + 1.0f);
    float z2 = z * z;
    float a = z * (1.0f - z2 * (1.0f / 3.0f - z2 * (1.0f / 5.0f - z2 * (1.0f / 7.0f - z2 * (1.0f / 9.0f - z2 / 11.0f)))));
    return reduced ? a + pi_f / 4.0f : a;
}

static float bno08x_atan2(float y, float x)
{
    float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (ax == 0.0f && ay == 0.0f) return 0.0f;
    float a = ay <= ax ? bno08x_atan01(ay / ax) : pi_f / 2.0f - bno08x_atan01(ax / ay);
    if (x < 0) a = pi_f - a;
    return y < 0 ? -a : a;
}

static bool bno08x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    bool rotation = false, acceleration = false;
    for (uint8_t slot = 0; slot < BNO08X_SLOTS; slot++) {
        const uint8_t *s = d + slot * BNO08X_SLOT;
        uint16_t length = le16(s);
        if ((length & 0x8000U) || s[2] != 3 || length < 9 || length > BNO08X_SLOT) continue;
        const uint8_t *r = s + 4, *end = s + length;
        while (r < end) {
            if (r[0] == 0xFB || r[0] == 0xFA) {
                r += 5;
            } else if (r[0] == 0x05 && r + 14 <= end) {
                for (uint8_t i = 0; i < 4; i++) v[3 + i] = (float)le16s(r + 4 + 2 * i) / 16384.0f;
                rotation = true;
                r += 14;
            } else if (r[0] == 0x01 && r + 10 <= end) {
                for (uint8_t i = 0; i < 3; i++) v[7 + i] = (float)le16s(r + 4 + 2 * i) / (256.0f * STANDARD_GRAVITY);
                acceleration = true;
                r += 10;
            } else {
                break;
            }
        }
    }
    if (!rotation || !acceleration) return false;
    float i = v[3], j = v[4], k = v[5], real = v[6];
    float sine = 2.0f * (real * j - k * i);
    if (sine > 1.0f) sine = 1.0f;
    if (sine < -1.0f) sine = -1.0f;
    v[0] = bno08x_atan2(2.0f * (real * k + i * j), 1.0f - 2.0f * (j * j + k * k)) * (180.0f / pi_f);
    v[1] = bno08x_atan2(sine, sensor_sqrt(1.0f - sine * sine)) * (180.0f / pi_f);
    v[2] = bno08x_atan2(2.0f * (real * i + j * k), 1.0f - 2.0f * (i * i + j * j)) * (180.0f / pi_f);
    return true;
}

const sensor_chip_tst sensor_bno085_st = {
    .name_pc = "BNO085", .address_u8 = 0x4A, .power_up_ms_u16 = 200,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(300, 5, 0, 1, 0, 1), BNO08X_SKIP4, BNO08X_SKIP4, BNO08X_SKIP4,
                                          SENSOR_WRITE_WAIT(10, 6, 0, 2, 0, 0xF9, 0),
                                          {.rx_len_u16 = 20, .at_u8 = 4, .mask_u8 = 0xFF, .value_u8 = 0xF8}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(BNO08X_SKIP4, BNO08X_FEATURE(0x05), BNO08X_FEATURE(0x01), SENSOR_PAUSE(5),
                                          BNO08X_SKIP, BNO08X_SKIP),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT),
                                          SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT),
                                          SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT)),
    },
    .data_size_u16 = BNO08X_SLOT * BNO08X_SLOTS,
    SENSOR_CHANNELS({"yaw", "deg"}, {"pitch", "deg"}, {"roll", "deg"},
                    {"quaternion_i", ""}, {"quaternion_j", ""}, {"quaternion_k", ""}, {"quaternion_real", ""},
                    {"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}),
    .decode = bno08x_decode,
};

/* BNO086: the BNO085's driver under the BNO086's name. Goes at the end of src/chips/bno.c (it uses that file's BNO08X_*
   macros and bno08x_decode). */
const sensor_chip_tst sensor_bno086_st = {
    .name_pc = "BNO086", .address_u8 = 0x4A, .power_up_ms_u16 = 200,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE_WAIT(300, 5, 0, 1, 0, 1), BNO08X_SKIP4, BNO08X_SKIP4, BNO08X_SKIP4,
                                          SENSOR_WRITE_WAIT(10, 6, 0, 2, 0, 0xF9, 0),
                                          {.rx_len_u16 = 20, .at_u8 = 4, .mask_u8 = 0xFF, .value_u8 = 0xF8}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(BNO08X_SKIP4, BNO08X_FEATURE(0x05), BNO08X_FEATURE(0x01), SENSOR_PAUSE(5),
                                          BNO08X_SKIP, BNO08X_SKIP),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT),
                                          SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT),
                                          SENSOR_READ_ONLY(BNO08X_SLOT), SENSOR_READ_ONLY(BNO08X_SLOT)),
    },
    .data_size_u16 = BNO08X_SLOT * BNO08X_SLOTS,
    SENSOR_CHANNELS({"yaw", "deg"}, {"pitch", "deg"}, {"roll", "deg"},
                    {"quaternion_i", ""}, {"quaternion_j", ""}, {"quaternion_k", ""}, {"quaternion_real", ""},
                    {"acceleration_x", "g"}, {"acceleration_y", "g"}, {"acceleration_z", "g"}),
    .decode = bno08x_decode,
};
