#ifndef SENSOR_CHIPS_H
#define SENSOR_CHIPS_H

#include "sensor.h"

/*
 * The chips the sensor machine knows, one sensor_chip_tst each in src/chips/. A program that names its chip has only
 * that one in its flash (with -fdata-sections -Wl,--gc-sections); sensor_chips_apst has them all.
 */
#ifndef SENSOR_CHIP_LIST
#define SENSOR_CHIP_LIST(X) \
    X(ad7705) X(ade7953) X(ads1015) X(ads1115) X(ads1220) X(ads1256) X(ads1292r) X(adt7410) X(adxl343) X(adxl345) \
    X(adxl362) X(adxl375) X(ags02ma) X(aht10) X(aht20) X(aht21) X(am2301b) X(am2315) X(am2315c) X(am2320) \
    X(am2321) X(amg8833) X(apds9306) X(apds9930) X(apds9960) X(apds9999) X(as3935) X(as5048a) X(as5600) X(as7262) \
    X(as7263) X(as7265x) X(as7331) X(as7341) X(as7343) X(at42qt1070) X(atm90e32) X(bh1745) X(bh1750) X(bme280) \
    X(bme680) X(bme688) X(bmp085) X(bmp180) X(bmp280) X(bmp388) X(bmp390) X(bmp580) X(bmp581) X(bmp585) X(bno055) \
    X(bno085) X(bno086) X(bq27441) X(cap1188) X(cbc921) X(ccs811) X(chirp) X(dht20) X(dps310) X(ds3231) X(ds3232m) \
    X(emc2101) X(ens160) X(ens161) X(fxas21002) X(fxos8700) X(h3lis331dl) X(hdc1008) X(hdc1080) X(hdc2010) \
    X(hdc2080) X(hdc3020) X(hdc3021) X(hdc3022) X(hm3301) X(hmc5883l) X(hts221) X(htu21d) X(htu31) X(icm20602) \
    X(icm20649) X(icm20689) X(icm20948) X(ina238) X(ina3221) X(isl29125) X(ism330dhcx) X(ist8310) X(kx134) \
    X(l3gd20h) X(lc709203f) X(lidarlite_v3) X(lidarlite_v4) X(lis2dh12) X(lis2mdl) X(lis331hh) X(lis3dh) \
    X(lis3mdl) X(lm73) X(lm75a) X(lps22hb) X(lps22hh) X(lps25hb) X(lps28dfw) X(lps33hw) X(lps35hw) \
    X(lsm303agr_accelerometer) X(lsm303agr_magnetic) X(lsm303dlhc_accelerometer) X(lsm303dlhc_magnetic) X(lsm6ds3) \
    X(lsm6ds33) X(lsm6ds3trc) X(lsm6dsl) X(lsm6dso) X(lsm6dso32) X(lsm6dsox) X(lsm6dsv16x) X(lsm9ds0_gyroscope) \
    X(lsm9ds0_motion) X(lsm9ds1_imu) X(lsm9ds1_magnetic) X(ltc2471) X(ltc2473) X(ltr303) X(ltr329) X(ltr390) \
    X(max17043) X(max30100) X(max30101) X(max31855) X(max31856) X(max31865) X(max31865_pt1000) X(max44009) \
    X(max6675) X(mcp3008) X(mcp3208) X(mcp9600) X(mcp9601) X(mcp9808) X(mlx90393) X(mlx90614) X(mlx90632) \
    X(mlx90640) X(mma8451) X(mmc5603) X(mmc5983ma) X(mpl115a2) X(mpl3115a2) X(mpr121) X(mprls) X(mpu6050) \
    X(mpu6500) X(ms5803_14ba) X(ms5837_02ba) X(ms5837_30ba) X(ms8607_pt) X(ms8607_rh) X(msa301) X(msa311) \
    X(mt6701) X(nau7802) X(opt4048) X(paj7620) X(pcf8591) X(pct2075) X(pmsa003i) X(qmc5883l) X(qmc5883p) \
    X(rcwl1601) X(sc7a20) X(scd30) X(scd40) X(scd41) X(scd43) X(seesaw_soil) X(sen54) X(sen55) X(sen66) X(sgp30) \
    X(sgp40) X(sgp41) X(sht30) X(sht40) X(sht41) X(sht45) X(shtc3) X(si1145) X(si7021) X(spa06_003) X(sps30) \
    X(stcc4) X(tc74a0) X(tcs3430) X(tcs3448) X(tcs34725) X(tmag5273a1) X(tmag5273a2) X(tmf8801) X(tmf8806) \
    X(tmp006) X(tmp007) X(tmp102) X(tmp1075) X(tmp117) X(tmp119) X(tmp468) X(tsc2046) X(tsl2561) X(tsl2585) \
    X(tsl2591) X(vcnl4010) X(vcnl4020) X(vcnl4030) X(vcnl4040) X(vcnl4200) X(veml6030) X(veml6075) X(veml7700) \
    X(vl53l0x) X(vl53l1x) X(vl53l4cd) X(vl53l4cx) X(vl53l5cx) X(vl53l7cx) X(vl6180x)
#endif

#define SENSOR_CHIP_DECLARE(NAME) extern const sensor_chip_tst sensor_##NAME##_st;
SENSOR_CHIP_LIST(SENSOR_CHIP_DECLARE)

extern const sensor_chip_tst *const sensor_chips_apst[];
extern const uint16_t sensor_chip_cnt_u16;

#endif
