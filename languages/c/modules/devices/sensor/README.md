# Sensor machine

One CHSM state machine (`inc/sensor.h`, drawing `doc/sensor.html`) reads every sensor chip on I2C or SPI. What differs
from chip to chip is data: a `sensor_chip_tst` in `src/chips/` says which bytes go over the bus and how the answer
becomes values in physical units. The machine finds the chip and checks its identity, sets it up, reads it every
period or on `SIG_SENSOR_READ`, sends `SIG_SENSOR_VALUES`, `SIG_SENSOR_ONLINE` and `SIG_SENSOR_OFFLINE`, and sleeps
and wakes on `SIG_SENSOR_SLEEP` / `SIG_SENSOR_WAKE`.

## The chips

`inc/sensor_chips.h` lists every chip the machine knows (`SENSOR_CHIP_LIST`); `sensor_chips_apst` holds them all. A
program that names its chip (`&sensor_bme280_st`) links only that one with `-fdata-sections -Wl,--gc-sections`.

The list is written from the files in `src/chips/`; run it after adding or removing a chip:

```bash
python list_chips.py          # prints "sensor_chips.h: N chips"
```

A chip's file is grouped by maker or kind (`bosch_pressure.c`, `st_imu.c`, `thermocouple.c`); chips added one by one
have a file of their own (`max6675.c`, `ina3221.c`). Each one names its bus, address, identity check, set-up writes,
read sequence and channels (name, unit, range).

## Checked against an emulated chip

In embeddyn every chip here also has a Renode model, and the sensor bench runs this machine as firmware on an emulated
STM32L476 against it, compares the values with what the model was set to, then changes them and reads again
(embeddyn `docs/reference/sensor-chips.md`). embeddyn's `sensor new | try | add` commands write a new chip's model,
driver and bench case together; `sensor add` puts the driver into `src/chips/` and rewrites `inc/sensor_chips.h`.
