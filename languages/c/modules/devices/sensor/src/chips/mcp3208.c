/* Microchip MCP3208 (MCP3204), 12-bit ADC with 8 (4) inputs on SPI (mode 0), data sheet DS21298E section 5. One frame per input:
   the start bit is placed at bit 6 of the one byte sent, so that SGL/DIFF, D2..D0, the clock that ends the sample and the null
   bit fill that byte; the two bytes read after it hold B11..B4 and B3..B0 followed by the start of the LSB-first copy
   (B1 B2 B3 B4), which checks the frame. There is no identity: the check reads the null bit (0) of a conversion of CH0, in
   bit 3 of the byte after a start byte of 0x03. MCP3208_VREF_V is the voltage on the board's VREF pin. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define MCP3208_VREF_V          5.0f
#define MCP3208_SINGLE(CH)      SENSOR_READ(2, 0x40 | 0x20 | (CH) << 2)     /* start, SGL = 1, D2..D0 */

static bool mcp3208_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 8; i++)
    {
        const uint8_t *frame = d + 2 * i;
        uint16_t code = (uint16_t)(frame[0] << 4 | frame[1] >> 4);
        uint8_t copy = frame[1] & 0x0F;                             /* B1 B2 B3 B4, low bit first */
        uint8_t want = (uint8_t)(((code >> 1) & 1) << 3 | ((code >> 2) & 1) << 2 | ((code >> 3) & 1) << 1 | ((code >> 4) & 1));

        if (copy != want) return false;
        v[i] = (float)code * (MCP3208_VREF_V / 4096.0f);
    }
    return true;
}

const sensor_chip_tst sensor_mcp3208_st = {
    .name_pc = "MCP3208", .address_u8 = 0x00, .spi_mode_u8 = 0, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x03), .rx_len_u16 = 1, .at_u8 = 0, .mask_u8 = 0x08, .value_u8 = 0x00}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_PAUSE(1)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(MCP3208_SINGLE(0), MCP3208_SINGLE(1), MCP3208_SINGLE(2), MCP3208_SINGLE(3),
                                          MCP3208_SINGLE(4), MCP3208_SINGLE(5), MCP3208_SINGLE(6), MCP3208_SINGLE(7)),
    },
    .data_size_u16 = 16,
    SENSOR_CHANNELS({"channel0", "V"}, {"channel1", "V"}, {"channel2", "V"}, {"channel3", "V"},
                    {"channel4", "V"}, {"channel5", "V"}, {"channel6", "V"}, {"channel7", "V"}),
    .decode = mcp3208_decode,
};
