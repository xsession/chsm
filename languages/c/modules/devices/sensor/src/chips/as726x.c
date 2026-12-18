/* ams AS7263 and AS7265x spectral sensors behind the AS726x virtual registers at 0x49 (AS7263 data sheet v1-00, AS7265x
   DS000612, SparkFun AS726X and AS7265x libraries). STATUS 0x00 (TX_VALID 1, RX_VALID 0), WRITE 0x01, READ 0x02: wait for
   TX_VALID clear, write the virtual address (bit 7 for a write, then the value), wait for RX_VALID, read READ. */
#include <string.h>
#include "sensor_chips.h"
#include "sensor_math.h"

#define AMS_ASK(REG)         SENSOR_POLL(50, 0x02, 0x00, 0x00), SENSOR_WRITE(0x01, REG), SENSOR_POLL(50, 0x01, 0x01, 0x00)
#define AMS_READ(REG)        AMS_ASK(REG), SENSOR_READ(1, 0x02)
#define AMS_READ2(REG)       AMS_READ(REG), AMS_READ((REG) + 1)
#define AMS_READ4(REG)       AMS_READ2(REG), AMS_READ2((REG) + 2)
#define AMS_WRITE(REG, VAL)  SENSOR_POLL(50, 0x02, 0x00, 0x00), SENSOR_WRITE(0x01, (REG) | 0x80), \
                             SENSOR_POLL(50, 0x02, 0x00, 0x00), SENSOR_WRITE(0x01, VAL)
#define AMS_DISCARD          {SENSOR_TX(0x02), .rx_len_u16 = 1}

/* AS7263: HW version 0x01 = 0x3F tells it from the AS7262 (0x3E). Gain 16x, 36 x 2.8 ms, bank mode 2: the calibrated
   floats (high byte first) of R, S, T, U, V, W and the temperature. */
static bool as7263_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 6; i++) {
        uint32_t bits = be32(d + 4 * i);
        if ((bits & 0x7F800000UL) == 0x7F800000UL) return false;
        memcpy(&v[i], &bits, sizeof(bits));
    }
    v[6] = (int8_t)d[24];
    return true;
}

const sensor_chip_tst sensor_as7263_st = {
    .name_pc = "AS7263", .address_u8 = 0x49, .power_up_ms_u16 = 1000,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(AMS_DISCARD, AMS_ASK(0x01), SENSOR_ID(0x3F, 0x02)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(AMS_WRITE(0x05, 36), AMS_WRITE(0x04, 0x28), SENSOR_PAUSE(210)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(AMS_READ4(0x14), AMS_READ4(0x18), AMS_READ4(0x1C), AMS_READ4(0x20),
                                          AMS_READ4(0x24), AMS_READ4(0x28), AMS_READ(0x06)),
    },
    .data_size_u16 = 25,
    SENSOR_CHANNELS({"band610", "uW/cm2"}, {"band680", "uW/cm2"}, {"band730", "uW/cm2"}, {"band760", "uW/cm2"}, {"band810", "uW/cm2"},
                    {"band860", "uW/cm2"}, {"temperature", "degC"}), .decode = as7263_decode,
};

/* AS7265x: HW version L 0x01 = 0x41 and both slaves present (DEV_SEL 0x4F bits 5..4). Gain 16x, 59 x 2.8 ms, one-shot of
   all channels (bank mode 3), DATA_RDY, then the raw counts (high byte first) of each device by DEV_SEL. Counts per
   uW/cm2: 35 x 59 x 2.8 / 166 (the AS7263's sensitivity). 16 values at most: A-L and R-U; V and W are left out. */
static bool as7265x_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 16; i++) v[i] = be16(d + 2 * i) * (166.0f / (35.0f * 59.0f * 2.8f));
    return true;
}

const sensor_chip_tst sensor_as7265x_st = {
    .name_pc = "AS7265X", .address_u8 = 0x49, .power_up_ms_u16 = 1000,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(AMS_DISCARD, AMS_ASK(0x01), SENSOR_ID(0x41, 0x02),
                                          AMS_ASK(0x4F), {SENSOR_TX(0x02), .rx_len_u16 = 1, .mask_u8 = 0x30, .value_u8 = 0x30}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(AMS_WRITE(0x05, 59), AMS_WRITE(0x04, 0x2C)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(AMS_WRITE(0x04, 0x2C), SENSOR_PAUSE(340), AMS_ASK(0x04),
                                          {SENSOR_TX(0x02), .rx_len_u16 = 1, .mask_u8 = 0x02, .value_u8 = 0x02, .patience_ms_u16 = 200},
                                          AMS_WRITE(0x4F, 2), AMS_READ2(0x08), AMS_READ2(0x0A), AMS_READ2(0x0C), AMS_READ2(0x0E), AMS_READ2(0x10), AMS_READ2(0x12),
                                          AMS_WRITE(0x4F, 1), AMS_READ2(0x08), AMS_READ2(0x0A), AMS_READ2(0x0C), AMS_READ2(0x0E), AMS_READ2(0x10), AMS_READ2(0x12),
                                          AMS_WRITE(0x4F, 0), AMS_READ2(0x08), AMS_READ2(0x0A), AMS_READ2(0x0C), AMS_READ2(0x0E)),
    },
    .data_size_u16 = 32,
    SENSOR_CHANNELS({"band_a", "uW/cm2"}, {"band_b", "uW/cm2"}, {"band_c", "uW/cm2"}, {"band_d", "uW/cm2"}, {"band_e", "uW/cm2"},
                    {"band_f", "uW/cm2"}, {"band_g", "uW/cm2"}, {"band_h", "uW/cm2"}, {"band_i", "uW/cm2"}, {"band_j", "uW/cm2"},
                    {"band_k", "uW/cm2"}, {"band_l", "uW/cm2"}, {"band_r", "uW/cm2"}, {"band_s", "uW/cm2"}, {"band_t", "uW/cm2"},
                    {"band_u", "uW/cm2"}), .decode = as7265x_decode,
};
