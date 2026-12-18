/* NXP PCF8591 4-channel 8-bit ADC (data sheet rev 7; Linux hwmon/pcf8591.c): no identity register. Control byte 0x44:
   analog output on (the oscillator runs with AINC, as the sheet asks), four single-ended inputs, auto-increment from
   channel 0. A read gives the previous result first, then channels 0-3. VREF 5 V, AGND 0 V as on the YL-40 module. */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool pcf8591_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    for (uint8_t i = 0; i < 4; i++) v[i] = d[1 + i] * (5.0f / 256.0f);
    return true;
}

const sensor_chip_tst sensor_pcf8591_st = {
    .name_pc = "PCF8591", .address_u8 = 0x48, .power_up_ms_u16 = 1,
    .job_ast = {
        [SENSOR_CONFIGURE] = SENSOR_STEPS(SENSOR_WRITE(0x44)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_WRITE(0x44), SENSOR_READ_ONLY(5)),
    },
    .data_size_u16 = 5, SENSOR_CHANNELS({"voltage0", "V"}, {"voltage1", "V"}, {"voltage2", "V"}, {"voltage3", "V"}), .decode = pcf8591_decode,
};
