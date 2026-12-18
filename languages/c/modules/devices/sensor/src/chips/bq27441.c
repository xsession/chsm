/* TI BQ27441-G1 fuel gauge at 0x55 (data sheet and technical reference; SparkFun BQ27441 library): Control() DEVICE_TYPE
   (subcommand 0x0001 written to 0x00, the answer read at 0x00) is 0x0421. Measures voltage (0x04, mV), state of charge
   (0x1C, %), average current (0x10, mA signed) and temperature (0x02, 0.1 K). The design capacity is left to the
   application (it needs the unseal and CONFIG UPDATE sequence). */
#include "sensor_chips.h"
#include "sensor_math.h"

static bool bq27441_decode(const uint8_t *cal, const uint8_t *d, float *v)
{
    (void)cal;
    v[0] = le16(d) / 1000.0f;
    v[1] = le16(d + 2);
    v[2] = le16s(d + 4);
    v[3] = le16(d + 6) / 10.0f - 273.15f;
    return true;
}

const sensor_chip_tst sensor_bq27441_st = {
    .name_pc = "BQ27441", .address_u8 = 0x55, .power_up_ms_u16 = 10,
    .job_ast = {
        [SENSOR_IDENTIFY]  = SENSOR_STEPS(SENSOR_WRITE(0x00, 0x01, 0x00), SENSOR_ID(0x21, 0x00), SENSOR_ID(0x04, 0x01)),
        [SENSOR_MEASURE]   = SENSOR_STEPS(SENSOR_READ(2, 0x04), SENSOR_READ(2, 0x1C), SENSOR_READ(2, 0x10), SENSOR_READ(2, 0x02)),
    },
    .data_size_u16 = 8, SENSOR_CHANNELS({"voltage", "V"}, {"charge", "%"}, {"current", "mA"}, {"temperature", "degC"}),
    .decode = bq27441_decode,
};
