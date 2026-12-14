#ifndef SENSOR_CHIPS_H
#define SENSOR_CHIPS_H

#include "sensor.h"

/*
 * The chips the sensor machine knows, one sensor_chip_tst each in src/chips/. A program that names its chip has only
 * that one in its flash (with -fdata-sections -Wl,--gc-sections); sensor_chips_apst has them all.
 */
#ifndef SENSOR_CHIP_LIST
#define SENSOR_CHIP_LIST(X) \
    X(bme280) X(hts221) X(lis3dh) X(lps22hb) X(sht30)
#endif

#define SENSOR_CHIP_DECLARE(NAME) extern const sensor_chip_tst sensor_##NAME##_st;
SENSOR_CHIP_LIST(SENSOR_CHIP_DECLARE)

extern const sensor_chip_tst *const sensor_chips_apst[];
extern const uint16_t sensor_chip_cnt_u16;

#endif
