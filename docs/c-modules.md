# C modules

`languages/c/modules` holds state machines that are ready to use in firmware: bus masters, CANopen and drivers for chips.
They run on [the CRF library](crf.md). Every module is a folder with its drawing in `doc/`, headers in `inc/`, code in
`src/` and mostly a unit test in `test/`.

| Folder | Modules |
| --- | --- |
| `protocols/` | `i2c_master`, `spi_master`, `canopen` ([README](../languages/c/modules/protocols/canopen/README.md)) |
| `devices/sensor` | one machine for 228 sensor chips on I2C and SPI ([README](../languages/c/modules/devices/sensor/README.md)) |
| `devices/adc`, `dac` | ADS1115, LTC2471; DAC8565 |
| `devices/temperature`, `humidity`, `pressure` | LM73, TMP468; HTS221, SHT30; LPS22HB |
| `devices/air_quality`, `gesture`, `proximity` | CCS811; APDS9960, MPR121; VCNL4040 |
| `devices/inertial_module`, `pulseoximeter` | LSM9DS1; MAX30100 |
| `devices/display`, `memory`, `rtc` | SSD1306; FRAM; CBC921, DS3232M |
| `interfaces` | the events between a module and the hardware (`i2c_driver_if.h`, `can_if.h` and others) |
| `signal_classes_modules` | the signal class of every module, so that no two use the same numbers |

A module does not touch registers of the microcontroller. It sends events such as "write these bytes to this I2C
address" and gets the result as an event; your program connects them to its driver.

## Build and test

The build needs CMake 3.19 or newer, a C compiler and two submodules: the CMake functions and the
[Unity](https://github.com/ThrowTheSwitch/Unity) test framework.

```bash
git submodule update --init languages/c/cmake_utils languages/c/unity
cmake -B build -S languages/c -DCHSM_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

`--test-dir` needs CMake 3.20; with 3.19, run `ctest` in the folder `build`.

One test alone:

```bash
cmake --build build -t lm73_test
ctest --test-dir build -V -R lm73_test
```

!!! note
    The normal build has only the modules that are switched on in
    [`modules/devices/CMakeLists.txt`](../languages/c/modules/devices/CMakeLists.txt): LTC2471, DAC8565, SHT30, FRAM and LM73,
    besides the protocols. The lines of the others are comments, or missing (ADS1115, CBC921 and the sensor machine).

## The CMake functions

They come from `languages/c/cmake_utils`. A module's `CMakeLists.txt` (this is LM73):

```cmake
add_module_lib(
        NAME
                lm73
        PACKAGE
                chsm
        SOURCE
                src/lm73.c
                src/lm73_functions.c
        INCLUDE
                inc
        LINK
                chsm::i2c_master
                signal_classes_modules
        DEFINES
                NDEBUG
        STANDARD
                11
)
```

This makes the static library `lm73`, also called `chsm::lm73`. When tests are on, it adds the folder `test/` too.
`add_module_test` there takes `NAME`, `SOURCE`, `INCLUDE`, `LINK`, `DEFINES` and `STANDARD`, makes a program and registers
it with `ctest`.

Files for cross compilers are in `languages/c/cmake_utils/compilers`, for example `toolchain-stm32l4.cmake`; pass one with
`-DCMAKE_TOOLCHAIN_FILE=`.

## A new driver for a sensor

First look at the [sensor machine](../languages/c/modules/devices/sensor/README.md): a chip that is read over I2C or SPI
usually needs only a table there, not a machine of its own.

For a machine of its own, run this in `languages/c/modules/devices`:

```bash
chsm new my_sensor
```

The result is a **draft** made from the LM73 temperature sensor: drawing, code and unit test, with your name in
place of `lm73`. Add `add_subdirectory(my_sensor)` to `devices/CMakeLists.txt`, and it builds and passes its test:

```bash
cmake -B build -S languages/c -DCHSM_BUILD_TESTS=ON
cmake --build build -t my_sensor_test
ctest --test-dir build --output-on-failure -R my_sensor
```

The test runs the driver on the real I2C master with a mock of the bus: start, reading, a wrong ID, a sensor that is
pulled out. What is left to do, for your chip:

1. Change the registers and the address in `inc/my_sensor_regs.h`, and `MY_SENSOR_ID_REG_VALUE` in `inc/my_sensor.h`. The
   draft has those of the LM73.
2. Give the module a signal class of its own: add `SIG_CLASS_MY_SENSOR` to
   `signal_classes_modules/inc/signal_classes_modules.h` and write it as `MY_SENSOR_SIG_CLASS` in `inc/my_sensor.h`. Until
   then every draft has class 600, so two of them must not be in one program.
3. Change the drawing to what your chip needs, and generate the code: `chsm run my_sensor/inc/my_sensor.h`.
4. Adapt `src/my_sensor_functions.c`, for example how the temperature is calculated, and the unit test.

For a module that is not a sensor, `chsm new my_module --kind crf` is the better start.
