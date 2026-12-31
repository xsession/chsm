#ifndef {{cookiecutter.module_name|upper}}_REGS_H_
#define {{cookiecutter.module_name|upper}}_REGS_H_

/*
 * These are the registers of the LM73 temperature sensor, so that the draft compiles and its test runs.
 * Change them to what the data sheet of the {{cookiecutter.module_name|upper}} says, and {{cookiecutter.module_name|upper}}_ID_REG_VALUE in {{cookiecutter.module_name}}.h too.
 */

// Device address
#define {{cookiecutter.module_name|upper}}_I2C_ADDRESS        0x48

// Registers
#define {{cookiecutter.module_name|upper}}_REG_TEMPERATURE    0x00
#define {{cookiecutter.module_name|upper}}_REG_CONFIG         0x01
#define {{cookiecutter.module_name|upper}}_REG_CTRLSTATUS     0x04
#define {{cookiecutter.module_name|upper}}_REG_ID             0x07

// Config register
typedef enum
{
    {{cookiecutter.module_name|upper}}_POWER_ON = 0x00,
    {{cookiecutter.module_name|upper}}_POWER_OFF = 0x80,
} {{cookiecutter.module_name}}_power_t;

// Control/status register
typedef enum
{
    {{cookiecutter.module_name|upper}}_RESOLUTION_11BIT = 0x00,
    {{cookiecutter.module_name|upper}}_RESOLUTION_12BIT = 0x20,
    {{cookiecutter.module_name|upper}}_RESOLUTION_13BIT = 0x40,
    {{cookiecutter.module_name|upper}}_RESOLUTION_14BIT = 0x60,
} {{cookiecutter.module_name}}_resolution_t;

#define {{cookiecutter.module_name|upper}}_MASK_RESOLUTION    (~0x60)

#endif /* {{cookiecutter.module_name|upper}}_REGS_H_ */
