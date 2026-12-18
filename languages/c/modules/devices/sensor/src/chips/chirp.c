/* Chirp! / I2C soil moisture sensor (Catnip Electronics, Miceuz's design) at 0x20, from the README and src/main.c of
   github.com/Miceuz/i2c-moisture-sensor. Commands: 00h capacitance, 02h address, 03h measure light, 04h light, 05h
   temperature, 09h busy; 16-bit values high byte first. A read of capacitance or temperature answers the previous
   measurement and starts a new one, so each is read, the busy flag polled to 0, and read again. Light: counts of the LED's
   discharge (fewer = brighter, 65535 = dark), measured on request; the README's Python example waits 1.5 s. The identity
   check reads the address register (02h), which holds the address the part answers on. */
#include "sensor_chips.h"
#include "sensor_math.h"

#define CHIRP_FRESH(REG, MS)    {SENSOR_TX(REG), .rx_len_u16 = 2},  SENSOR_POLL(MS, 0xFF, 0x00, 0x09), SENSOR_READ(2, REG)

static bool chirp_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = (float)be16(d);
    v[1] = (float)be16s(d + 2) * 0.1f;
    v[2] = (float)be16(d + 4);
    return true;
}

const sensor_chip_tst sensor_chirp_st = {
    .name_pc = "CHIRP", .address_u8 = 0x20, .power_up_ms_u16 = 20,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_ID(0x20, 0x02)),
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_PAUSE(1)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(CHIRP_FRESH(0x00, 50), CHIRP_FRESH(0x05, 50),
                                          SENSOR_WRITE(0x03), SENSOR_POLL(1500, 0xFF, 0x00, 0x09), SENSOR_READ(2, 0x04)),
    },
    .data_size_u16 = 6,
    SENSOR_CHANNELS({"capacitance", "counts"}, {"temperature", "degC"}, {"light", "counts"}),
    .decode = chirp_decode,
};
