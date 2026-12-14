#include "sensor_chips.h"

#define SENSOR_CHIP_ENTRY(NAME) &sensor_##NAME##_st,

const sensor_chip_tst *const sensor_chips_apst[] = {SENSOR_CHIP_LIST(SENSOR_CHIP_ENTRY)};
const uint16_t sensor_chip_cnt_u16 = sizeof(sensor_chips_apst) / sizeof(sensor_chips_apst[0]);
