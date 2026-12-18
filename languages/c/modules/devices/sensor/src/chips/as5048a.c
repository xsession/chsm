/* ams AS5048A angle encoder over SPI (data sheet v1-11; SimpleFOC MagneticSensorSPI AS5048_SPI): a read command 0xFFFF
   (parity 1, read, address 0x3FFF) in one frame, the angle in the next (NOP 0x0000 sent): bit 14 EF, bits 13..0 the angle.
   No identity register: the diagnostics' OCF bit (0x3FFD bit 8) is set once the chip runs. SPI mode 1 as SimpleFOC uses. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool as5048a_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    if (d[0] & 0x40) return false;                                   /* error flag */
    v[0] = (be16(d) & 0x3FFF) * (360.0f / 16384.0f);
    return true;
}

const sensor_chip_tst sensor_as5048a_st = {
    .name_pc = "AS5048A", .address_u8 = 0, .spi_mode_u8 = 1, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x7F, 0xFD),
                                          {.rx_len_u16 = 2, .at_u8 = 0, .mask_u8 = 0x41, .value_u8 = 0x01}),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0xFF, 0xFF), SENSOR_READ_ONLY(2)),
    },
    .data_size_u16 = 2, SENSOR_CHANNELS({"angle", "deg"}), .decode = as5048a_decode,
};
