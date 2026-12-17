/* Melexis: MLX90614, MLX90632 and MLX90640 infrared thermometers. */
#include "sensor_chips.h"
#include "sensor_math.h"

/* MLX90614: To1 and Ta, 0.02 K per count, each word with its PEC (CRC-8, x8+x2+x1+1) checked. */

static bool mlx90614_word(uint8_t command, const uint8_t *d, float *celsius)
{
    const uint8_t frame[5] = {0x5A << 1, command, 0x5A << 1 | 1, d[0], d[1]};
    if (sensor_crc8(frame, 5, 0x07, 0x00) != d[2] || (d[1] & 0x80)) return false;
    *celsius = le16(d) * 0.02f - 273.15f;
    return true;
}

static bool mlx90614_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    return mlx90614_word(0x07, d, &v[0]) && mlx90614_word(0x06, d + 3, &v[1]);
}

const sensor_chip_tst sensor_mlx90614_st = {
    .name_pc = "MLX90614", .address_u8 = 0x5A, .power_up_ms_u16 = 250,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x2E), .rx_len_u16 = 3, .mask_u8 = 0xFF, .value_u8 = 0x5A}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(3, 0x07), SENSOR_READ(3, 0x06)),
    },
    .data_size_u16 = 6, SENSOR_CHANNELS({"object_temperature", "degC"}, {"ambient_temperature", "degC"}),
    .decode = mlx90614_decode,
};

/*
 * MLX90632 (medical): continuous, a new measurement every 500 ms. The formulas of the data sheet and Melexis'
 * library, emissivity 1, five passes for the object temperature.
 */

static float mlx90632_long(const uint8_t *cal, int word)
{
    return (float)(int32_t)((uint32_t)be16(cal + 2 * word) | (uint32_t)be16(cal + 2 * word + 2) << 16);
}

static bool mlx90632_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    /* cal: words 240C-242F, then 2481-2482; d: status, then RAM 4000-4008 */
    float p_r = mlx90632_long(cal, 0) / 256.0f, p_g = mlx90632_long(cal, 2) / 1048576.0f;
    float p_t = mlx90632_long(cal, 4) / 17592186044416.0f, p_o = mlx90632_long(cal, 6) / 256.0f;
    float ea = mlx90632_long(cal, 24) / 65536.0f, eb = mlx90632_long(cal, 26) / 256.0f;
    float fa = mlx90632_long(cal, 28) / 70368744177664.0f, fb = mlx90632_long(cal, 30) / 68719476736.0f;
    float ga = mlx90632_long(cal, 32) / 68719476736.0f;
    float gb = be16s(cal + 2 * 34) / 1024.0f, ka = be16s(cal + 2 * 35) / 1024.0f;
    float ha = be16s(cal + 72) / 16384.0f, hb = be16s(cal + 74) / 1024.0f;
    int position = (be16(d) >> 2) & 0x1F;
    if (position != 1 && position != 2) return false;
    const uint8_t *ram = d + 2;
    float ambient_new = be16s(ram + 2 * 5), ambient_old = be16s(ram + 2 * 8);
    int other = position == 1 ? 2 : 1;
    int object_new = (be16s(ram + 2 * 3 * position) + be16s(ram + 2 * (3 * position + 1))) / 2;
    int object_old = (be16s(ram + 2 * 3 * other) + be16s(ram + 2 * (3 * other + 1))) / 2;
    float amb = ambient_new / 12.0f / (ambient_old + gb * ambient_new / 12.0f) * 524288.0f;
    float bsub = amb - p_r;
    v[1] = p_o + bsub / p_g + p_t * bsub * bsub;
    float sto = (float)((object_new + object_old) / 2) / 12.0f / (ambient_old + ka * ambient_new / 12.0f) * 524288.0f;
    float dut = (amb - eb) / ea + 25.0f, dut_k = dut + 273.15f, dut4 = dut_k * dut_k * dut_k * dut_k;
    float to = 25.0f;
    for (int i = 0; i < 5; i++) {
        float alpha = fa * ha * (1.0f + ga * (to - 25.0f) + fb * (dut - 25.0f));
        to = sensor_sqrt(sensor_sqrt(sto / alpha + dut4)) - 273.15f - hb;
    }
    v[0] = to;
    return true;
}

const sensor_chip_tst sensor_mlx90632_st = {
    .name_pc = "MLX90632", .address_u8 = 0x3A, .power_up_ms_u16 = 70,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x24, 0x0B), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0xFF, .value_u8 = 0x05}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_READ_CAL(72, 0x24, 0x0C), SENSOR_READ_CAL(4, 0x24, 0x81),
                                          SENSOR_WRITE(0x3F, 0xFF, 0x01, 0x00)),
        [SENSOR_MEASURE]   = SENSOR_STEPS({SENSOR_TX(0x3F, 0xFF), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0x01, .value_u8 = 0x01,
                                           .patience_ms_u16 = 1100},
                                          SENSOR_READ(20, 0x3F, 0xFF), SENSOR_WRITE(0x3F, 0xFF, 0x01, 0x00)),
    },
    .cal_size_u16 = 76, .data_size_u16 = 20,
    SENSOR_CHANNELS({"object_temperature", "degC"}, {"ambient_temperature", "degC"}), .decode = mlx90632_decode,
};

/*
 * MLX90640: the data sheet's calculation, one subpage at a time (the pixels of the subpage just measured), emissivity
 * 1. Channels: the mean, smallest and largest of those pixels, and Ta.
 */

#define MLX90640_EE(N) ((int32_t)be16(cal + 2 * (N)))

static float mlx90640_pow2(int n)
{
    float f = 1.0f;
    for (; n > 0; n--) f *= 2.0f;
    for (; n < 0; n++) f *= 0.5f;
    return f;
}

static int32_t mlx90640_nibble(const uint8_t *cal, int first, int k)
{
    return extend((uint32_t)MLX90640_EE(first + k / 4) >> (4 * (k % 4)), 4);
}

static float mlx90640_root4(float x) { return sensor_sqrt(sensor_sqrt(x)); }

static bool mlx90640_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    const uint8_t *aux = d + 2 * 0x300;
    uint16_t control = be16(d + 1664);
    int subpage = be16(d + 1666) & 1;
    /* supply: the reading is corrected to the resolution of the calibration */
    float kvdd = (float)(extend((uint32_t)MLX90640_EE(0x33) >> 8, 8) * 32);
    float vdd25 = (float)(((MLX90640_EE(0x33) & 0xFF) - 256) * 32 - 8192);
    float correction = mlx90640_pow2((int)((MLX90640_EE(0x38) >> 12) & 3) - (int)((control >> 10) & 3));
    float dv = (correction * be16s(aux + 2 * 0x2A) - vdd25) / kvdd;
    /* ambient */
    float kvptat = extend((uint32_t)MLX90640_EE(0x32) >> 10, 6) / 4096.0f, ktptat = extend((uint32_t)MLX90640_EE(0x32), 10) / 8.0f;
    float vptat25 = (float)(int16_t)MLX90640_EE(0x31), alphaptat = (float)(MLX90640_EE(0x10) >> 12) / 4.0f + 8.0f;
    float ptat = be16s(aux + 2 * 0x20), vbe = be16s(aux);
    float ta = (ptat / (ptat * alphaptat + vbe) * 262144.0f / (1.0f + kvptat * dv) - vptat25) / ktptat + 25.0f;
    float gain = (float)(int16_t)MLX90640_EE(0x30) / (float)be16s(aux + 2 * 0x0A);
    /* compensation pixel */
    float ktascale1 = mlx90640_pow2(((MLX90640_EE(0x38) >> 4) & 15) + 8), kvscale = mlx90640_pow2((MLX90640_EE(0x38) >> 8) & 15);
    int32_t offcp = extend((uint32_t)MLX90640_EE(0x3A), 10);
    if (subpage) offcp += extend((uint32_t)MLX90640_EE(0x3A) >> 10, 6);
    float ktacp = extend((uint32_t)MLX90640_EE(0x3B), 8) / ktascale1, kvcp = extend((uint32_t)MLX90640_EE(0x3B) >> 8, 8) / kvscale;
    float cp = be16s(aux + 2 * (subpage ? 0x28 : 0x08)) * gain - offcp * (1.0f + ktacp * (ta - 25.0f)) * (1.0f + kvcp * dv);
    float tgc = extend((uint32_t)MLX90640_EE(0x3C), 8) / 32.0f, ksta = extend((uint32_t)MLX90640_EE(0x3C) >> 8, 8) / 8192.0f;
    float cpalpha0 = (float)(MLX90640_EE(0x39) & 0x3FF) / mlx90640_pow2((MLX90640_EE(0x20) >> 12) + 27);
    float cpalpha1 = cpalpha0 * (1.0f + extend((uint32_t)MLX90640_EE(0x39) >> 10, 6) / 128.0f);
    /* temperature ranges */
    float step = (float)(((MLX90640_EE(0x3F) >> 12) & 3) * 10);
    float ct[4] = {-40.0f, 0.0f, ((MLX90640_EE(0x3F) >> 4) & 15) * step, 0.0f};
    ct[3] = ((MLX90640_EE(0x3F) >> 8) & 15) * step + ct[2];
    float kstoscale = mlx90640_pow2((MLX90640_EE(0x3F) & 15) + 8);
    float ksto[4] = {extend((uint32_t)MLX90640_EE(0x3D), 8) / kstoscale, extend((uint32_t)MLX90640_EE(0x3D) >> 8, 8) / kstoscale,
                     extend((uint32_t)MLX90640_EE(0x3E), 8) / kstoscale, extend((uint32_t)MLX90640_EE(0x3E) >> 8, 8) / kstoscale};
    float corr[4] = {1.0f / (1.0f + ksto[0] * 40.0f), 1.0f, 1.0f + ksto[1] * ct[2], 0.0f};
    corr[3] = corr[2] * (1.0f + ksto[2] * (ct[3] - ct[2]));
    float tak = ta + 273.15f, tatr = tak * tak * tak * tak;
    /* per pixel: row odd/even, column odd/even (counted from 1) */
    int32_t ktaavg[4] = {extend((uint32_t)MLX90640_EE(0x36) >> 8, 8), extend((uint32_t)MLX90640_EE(0x37) >> 8, 8),
                         extend((uint32_t)MLX90640_EE(0x36), 8), extend((uint32_t)MLX90640_EE(0x37), 8)};
    int32_t kvavg[4] = {extend((uint32_t)MLX90640_EE(0x34) >> 12, 4), extend((uint32_t)MLX90640_EE(0x34) >> 4, 4),
                        extend((uint32_t)MLX90640_EE(0x34) >> 8, 4), extend((uint32_t)MLX90640_EE(0x34), 4)};
    float alphascale = mlx90640_pow2((MLX90640_EE(0x20) >> 12) + 30);
    bool chess = (control & 0x1000U) != 0;
    float sum = 0.0f, smallest = 1e9f, largest = -1e9f;
    int count = 0;
    for (int p = 0; p < 768; p++) {
        int row = p / 32, column = p % 32;
        int pattern = chess ? ((row ^ p) & 1) : (row & 1);
        if (pattern != subpage) continue;
        uint32_t word = (uint32_t)MLX90640_EE(0x40 + p);
        int split = 2 * (row & 1) + (column & 1);
        float offset = (float)((int16_t)MLX90640_EE(0x11) + mlx90640_nibble(cal, 0x12, row) * (1 << ((MLX90640_EE(0x10) >> 8) & 15))
                               + mlx90640_nibble(cal, 0x18, column) * (1 << ((MLX90640_EE(0x10) >> 4) & 15))
                               + extend(word >> 10, 6) * (1 << (MLX90640_EE(0x10) & 15)));
        float alpha = (float)(MLX90640_EE(0x21) + mlx90640_nibble(cal, 0x22, row) * (1 << ((MLX90640_EE(0x20) >> 8) & 15))
                              + mlx90640_nibble(cal, 0x28, column) * (1 << ((MLX90640_EE(0x20) >> 4) & 15))
                              + extend(word >> 4, 6) * (1 << (MLX90640_EE(0x20) & 15))) / alphascale;
        float kta = (float)(ktaavg[split] + extend(word >> 1, 3) * (1 << (MLX90640_EE(0x38) & 15))) / ktascale1;
        float kv = (float)kvavg[split] / kvscale;
        float ir = be16s(d + 2 * p) * gain - offset * (1.0f + kta * (ta - 25.0f)) * (1.0f + kv * dv) - tgc * cp;
        float a = (alpha - tgc * (pattern ? cpalpha1 : cpalpha0)) * (1.0f + ksta * (ta - 25.0f));
        float sx = ksto[1] * mlx90640_root4(a * a * a * (ir + a * tatr));
        float to = mlx90640_root4(ir / (a * (1.0f - ksto[1] * 273.15f) + sx) + tatr) - 273.15f;
        int range = to < ct[1] ? 0 : to < ct[2] ? 1 : to < ct[3] ? 2 : 3;
        to = mlx90640_root4(ir / (a * corr[range] * (1.0f + ksto[range] * (to - ct[range]))) + tatr) - 273.15f;
        sum += to;
        count++;
        if (to < smallest) smallest = to;
        if (to > largest) largest = to;
    }
    if (count == 0) return false;
    v[0] = sum / (float)count;
    v[1] = smallest;
    v[2] = largest;
    v[3] = ta;
    return true;
}

const sensor_chip_tst sensor_mlx90640_st = {
    .name_pc = "MLX90640", .address_u8 = 0x33, .power_up_ms_u16 = 80,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x24, 0x0F), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0xFF, .value_u8 = 0x33}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_READ_CAL(1664, 0x24, 0x00), SENSOR_WRITE(0x80, 0x0D, 0x19, 0x01)),
        [SENSOR_MEASURE]   = SENSOR_STEPS({SENSOR_TX(0x80, 0x00), .rx_len_u16 = 2, .at_u8 = 1, .mask_u8 = 0x08, .value_u8 = 0x08,
                                           .patience_ms_u16 = 1200},
                                          SENSOR_READ(1664, 0x04, 0x00), SENSOR_READ(2, 0x80, 0x0D), SENSOR_READ(2, 0x80, 0x00),
                                          SENSOR_WRITE(0x80, 0x00, 0x00, 0x30)),
    },
    .cal_size_u16 = 1664, .data_size_u16 = 1668,
    SENSOR_CHANNELS({"object_temperature", "degC"}, {"smallest", "degC"}, {"largest", "degC"}, {"ambient_temperature", "degC"}),
    .decode = mlx90640_decode,
};
