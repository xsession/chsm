#ifndef PUMP_OD_H
#define PUMP_OD_H

/* Made by co_od.py from pump.eds; change that file, not this one. */

#include "canopen.h"
#include "co_pdo.h"
#include "co_sync.h"
#include "co_emcy.h"
#include "co_heartbeat.h"
#include "co_time.h"
#include "co_lss.h"
#include "co_sdo_client.h"
#include "co_storage.h"

typedef struct pump_od_tst
{
    char                    manufacturer_device_name_ac[10];    // 0x1008:0 Manufacturer device name
    char                    manufacturer_hardware_version_ac[2];    // 0x1009:0 Manufacturer hardware version
    char                    manufacturer_software_version_ac[4];    // 0x100A:0 Manufacturer software version
    int16_t                 set_points_speed_s16;    // 0x2100:1 Speed
    float                   set_points_pressure_f32;    // 0x2100:2 Pressure
    int16_t                 actual_values_speed_s16;    // 0x2101:1 Speed
    int16_t                 actual_values_temperature_s16;    // 0x2101:2 Temperature
    float                   actual_values_pressure_f32;    // 0x2101:3 Pressure
    char                    name_of_the_place_ac[24];    // 0x2102:0 Name of the place
    uint64_t                running_time_u64;    // 0x2103:0 Running time
    int8_t                  direction_s8;    // 0x2104:0 Direction
    uint8_t                 calibration_table_au8[600];    // 0x2105:0 Calibration table
    uint8_t                 clear_counters_u8;    // 0x2106:0 Clear counters
    uint8_t                 read_input_8_bit_inputs_u8;    // 0x6000:1 Inputs
    uint8_t                 write_output_8_bit_outputs_u8;    // 0x6200:1 Outputs
} pump_od_tst;

extern pump_od_tst pump_od_st;
extern co_node_tst pump_node_st;
extern object_dictionary_tst pump_dictionary_st;
extern co_sync_tst pump_sync_st;
extern co_emcy_tst pump_emcy_st;
extern co_time_tst pump_time_st;
extern co_heartbeat_tst pump_heartbeat_ast[2];
extern sdo_tst pump_sdo_servers_ast[1];
extern co_pdo_tst pump_rpdo_ast[2];
extern co_pdo_tst pump_tpdo_ast[3];
extern co_lss_slave_tst pump_lss_st;

/* from the application */
bool pump_lss_store(co_lss_slave_tst* self, uint8_t node_id_u8, uint16_t kbit_u16);
extern co_storage_tst pump_storage_st;    // the application defines it: co_storage.h
uint32_t pump_program(od_access_tst* access_pst);
uint32_t pump_on_clear(od_access_tst* access_pst);

/*
 * Configures pump_node_st and adds its services. Call it after chsm_ctor and before chsm_init; services without objects
 * of their own (a master, LSS master) are added after it.
 */
void pump_node_setup(uint8_t node_id_u8);

#endif
