/* Microchip MCP3008, 10-bit ADC with 8 inputs on SPI (mode 0). One frame per input: the start bit is placed at bit 6 of the one
   byte sent, so that SGL/DIFF, D2..D0, the sample clock and the null bit fill that byte and the two bytes read after it hold
   B9..B2 and B1 B0, followed by the low-bit-first copy (B1 B2 B3 ...), which checks the frame. There is no identity: the check
   reads the null bit (0) of a conversion of CH0, placed in bit 3 of the byte after a start byte of 0x03.
   MCP3008_VREF_V is the voltage on the board's VREF pin. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define MCP3008_VREF_V          5.0f
#define MCP3008_SINGLE(CH)      SENSOR_READ(2, 0x40 | 0x20 | (CH) << 2)     /* start, SGL = 1, D2..D0 */

static bool mcp3008_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 8; i++)
    {
        const uint8_t *frame = d + 2 * i;
        uint16_t code = (uint16_t)(frame[0] << 2 | frame[1] >> 6);

        if (((frame[1] >> 5) & 1) != ((code >> 1) & 1) || ((frame[1] >> 4) & 1) != ((code >> 2) & 1)) return false;
        v[i] = (float)code * (MCP3008_VREF_V / 1024.0f);
    }
    return true;
}

const sensor_chip_tst sensor_mcp3008_st = {
    .name_pc = "MCP3008", .address_u8 = 0x00, .spi_mode_u8 = 0, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS({SENSOR_TX(0x03), .rx_len_u16 = 1, .at_u8 = 0, .mask_u8 = 0x08, .value_u8 = 0x00}),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_PAUSE(1)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(MCP3008_SINGLE(0), MCP3008_SINGLE(1), MCP3008_SINGLE(2), MCP3008_SINGLE(3),
                                          MCP3008_SINGLE(4), MCP3008_SINGLE(5), MCP3008_SINGLE(6), MCP3008_SINGLE(7)),
    },
    .data_size_u16 = 16,
    SENSOR_CHANNELS({"channel0", "V"}, {"channel1", "V"}, {"channel2", "V"}, {"channel3", "V"},
                    {"channel4", "V"}, {"channel5", "V"}, {"channel6", "V"}, {"channel7", "V"}),
    .decode = mcp3008_decode,
};
