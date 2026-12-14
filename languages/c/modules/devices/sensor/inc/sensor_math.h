#ifndef SENSOR_MATH_H
#define SENSOR_MATH_H

#include <stdbool.h>
#include <stdint.h>

/* Numbers out of the bytes a sensor sent. */

static inline uint16_t be16(const uint8_t *d) { return (uint16_t)(d[0] << 8 | d[1]); }
static inline uint16_t le16(const uint8_t *d) { return (uint16_t)(d[1] << 8 | d[0]); }
static inline int16_t be16s(const uint8_t *d) { return (int16_t)be16(d); }
static inline int16_t le16s(const uint8_t *d) { return (int16_t)le16(d); }
static inline uint32_t be24(const uint8_t *d) { return (uint32_t)d[0] << 16 | (uint32_t)d[1] << 8 | d[2]; }
static inline uint32_t le24(const uint8_t *d) { return (uint32_t)d[2] << 16 | (uint32_t)d[1] << 8 | d[0]; }
static inline uint32_t be32(const uint8_t *d) { return be24(d) << 8 | d[3]; }
static inline uint32_t le32(const uint8_t *d) { return le24(d) | (uint32_t)d[3] << 24; }

/* Two's complement of the lowest bits. */
static inline int32_t extend(uint32_t value, uint8_t bits)
{
    uint32_t sign = 1UL << (bits - 1);
    value &= (sign << 1) - 1;
    return (int32_t)((value ^ sign) - sign);
}

/* CRC-8, most significant bit first. Sensirion and others: polynomial 0x31, start 0xFF. */
uint8_t sensor_crc8(const uint8_t *data, uint16_t len, uint8_t polynomial, uint8_t start);

/* Words that each come with a CRC-8 (0x31, 0xFF): true when all are right. */
bool sensor_words_ok(const uint8_t *data, uint8_t words);

float sensor_exp(float x);
float sensor_ln(float x);
float sensor_sqrt(float x);
float sensor_pow(float base, float exponent);

#endif
