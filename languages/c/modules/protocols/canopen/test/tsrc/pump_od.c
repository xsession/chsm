#include "pump_od.h"

/* Made by co_od.py from pump.eds; change that file, not this one. */

co_node_tst pump_node_st;

pump_od_tst pump_od_st = {
    .manufacturer_device_name_ac = "CHSM pump",
    .manufacturer_hardware_version_ac = "A",
    .manufacturer_software_version_ac = "1.0",
    .set_points_speed_s16 = 0,
    .set_points_pressure_f32 = 1.5f,
    .actual_values_speed_s16 = 0,
    .actual_values_temperature_s16 = 250,
    .actual_values_pressure_f32 = 0.0f,
    .name_of_the_place_ac = "cellar",
    .running_time_u64 = 0ull,
    .direction_s8 = -1,
    .calibration_table_au8 = {0},
    .clear_counters_u8 = 0u,
    .read_input_8_bit_inputs_u8 = 0u,
    .write_output_8_bit_outputs_u8 = 0u,
};

static const co_comm_tst comm_cst = {
    .device_type_u32 = 0x00020191, .guard_time_ms_u16 = 0, .life_time_factor_u8 = 0, .heartbeat_ms_u16 = 0,
    .identity_au32 = {0x0u, 0x501u, 0x10002u, 0x12345678u}, .error_behaviour_u8 = 0,
};
co_sync_tst pump_sync_st;
static const co_sync_par_tst sync_cst = {0x80u, 0u, 0u, 0};
co_emcy_tst pump_emcy_st;
static const co_emcy_par_tst emcy_cst = {CO_COB(0x80), 0, NULL, 0, false};
co_time_tst pump_time_st;
co_heartbeat_tst pump_heartbeat_ast[2];
sdo_tst pump_sdo_servers_ast[1];
static const sdo_par_tst sdo_servers_cast[1] = {{0x80000000u, 0x80000000u, 0}};
co_pdo_tst pump_rpdo_ast[2];
static const co_pdo_par_tst rpdo_cast[2] = {
    {.number_u16 = 1, .cob_id_u32 = CO_COB(0x200), .type_u8 = 255, .inhibit_100us_u16 = 0, .event_ms_u16 = 0, .sync_start_u8 = 0,
     .map_count_u8 = 2, .map_au32 = {0x62000108, 0x21000110}},
    {.number_u16 = 2, .cob_id_u32 = CO_COB(0x300), .type_u8 = 1, .inhibit_100us_u16 = 0, .event_ms_u16 = 0, .sync_start_u8 = 0,
     .map_count_u8 = 1, .map_au32 = {0x21000220}},
};
co_pdo_tst pump_tpdo_ast[3];
static const co_pdo_par_tst tpdo_cast[3] = {
    {.number_u16 = 1, .cob_id_u32 = CO_COB(0x180), .type_u8 = 255, .inhibit_100us_u16 = 100, .event_ms_u16 = 0, .sync_start_u8 = 0,
     .map_count_u8 = 1, .map_au32 = {0x60000108}},
    {.number_u16 = 2, .cob_id_u32 = CO_COB(0x280), .type_u8 = 1, .inhibit_100us_u16 = 0, .event_ms_u16 = 0, .sync_start_u8 = 0,
     .map_count_u8 = 3, .map_au32 = {0x21010110, 0x21010210, 0x21010320}},
    {.number_u16 = 3, .cob_id_u32 = CO_COB(0x380), .type_u8 = 254, .inhibit_100us_u16 = 0, .event_ms_u16 = 100, .sync_start_u8 = 0,
     .map_count_u8 = 1, .map_au32 = {0x10010008}},
};
co_lss_slave_tst pump_lss_st;
static const uint8_t count1_cu8 = 1;
static const uint8_t count2_cu8 = 2;
static const uint8_t count4_cu8 = 4;
static const uint8_t count3_cu8 = 3;
static const uint8_t count5_cu8 = 5;
static const uint8_t count6_cu8 = 6;
static const od_limits_tst limits_2100_1_cst = {true, (uint32_t)-3000, (uint32_t)3000, NULL};
static const od_limits_tst limits_2104_0_cst = {true, (uint32_t)-1, (uint32_t)1, NULL};

static const od_entry_tst entries_cast[] = {
    OD_NUMBER(OD_MLX(0x1000, 0), pump_node_st.comm_st.device_type_u32, OD_ATTR_READ),
    OD_NUMBER(OD_MLX(0x1001, 0), pump_emcy_st.error_register_u8, OD_ATTR_READ | OD_ATTR_MAPPABLE),
    OD_NUMBER_HOOK(OD_MLX(0x1003, 0), pump_emcy_st.history_count_u8, OD_ATTR_RW, co_emcy_history_hook, &pump_emcy_st),
    OD_NUMBER_HOOK(OD_MLX(0x1003, 1), pump_emcy_st.history_au32[0], OD_ATTR_READ, co_emcy_history_hook, &pump_emcy_st),
    OD_NUMBER_HOOK(OD_MLX(0x1003, 2), pump_emcy_st.history_au32[1], OD_ATTR_READ, co_emcy_history_hook, &pump_emcy_st),
    OD_NUMBER_HOOK(OD_MLX(0x1003, 3), pump_emcy_st.history_au32[2], OD_ATTR_READ, co_emcy_history_hook, &pump_emcy_st),
    OD_NUMBER_HOOK(OD_MLX(0x1003, 4), pump_emcy_st.history_au32[3], OD_ATTR_READ, co_emcy_history_hook, &pump_emcy_st),
    OD_NUMBER_HOOK(OD_MLX(0x1003, 5), pump_emcy_st.history_au32[4], OD_ATTR_READ, co_emcy_history_hook, &pump_emcy_st),
    OD_NUMBER_HOOK(OD_MLX(0x1003, 6), pump_emcy_st.history_au32[5], OD_ATTR_READ, co_emcy_history_hook, &pump_emcy_st),
    OD_NUMBER_HOOK(OD_MLX(0x1003, 7), pump_emcy_st.history_au32[6], OD_ATTR_READ, co_emcy_history_hook, &pump_emcy_st),
    OD_NUMBER_HOOK(OD_MLX(0x1003, 8), pump_emcy_st.history_au32[7], OD_ATTR_READ, co_emcy_history_hook, &pump_emcy_st),
    OD_NUMBER_HOOK(OD_MLX(0x1005, 0), pump_sync_st.par_st.cob_id_u32, OD_ATTR_RW | OD_ATTR_STORE, co_sync_par_hook, &pump_sync_st),
    OD_NUMBER_HOOK(OD_MLX(0x1006, 0), pump_sync_st.par_st.period_us_u32, OD_ATTR_RW | OD_ATTR_STORE, co_sync_par_hook, &pump_sync_st),
    OD_NUMBER(OD_MLX(0x1007, 0), pump_sync_st.par_st.window_us_u32, OD_ATTR_RW | OD_ATTR_STORE),
    OD_ENTRY_HOOK(OD_MLX(0x1008, 0), pump_od_st.manufacturer_device_name_ac, OD_ATTR_READ | OD_ATTR_STRING, NULL, NULL),
    OD_ENTRY_HOOK(OD_MLX(0x1009, 0), pump_od_st.manufacturer_hardware_version_ac, OD_ATTR_READ | OD_ATTR_STRING, NULL, NULL),
    OD_ENTRY_HOOK(OD_MLX(0x100A, 0), pump_od_st.manufacturer_software_version_ac, OD_ATTR_READ | OD_ATTR_STRING, NULL, NULL),
    OD_NUMBER(OD_MLX(0x100C, 0), pump_node_st.comm_st.guard_time_ms_u16, OD_ATTR_RW | OD_ATTR_STORE),
    OD_NUMBER(OD_MLX(0x100D, 0), pump_node_st.comm_st.life_time_factor_u8, OD_ATTR_RW | OD_ATTR_STORE),
    OD_NUMBER(OD_MLX(0x1010, 0), count1_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1010, 1), pump_storage_st.store_u32, OD_ATTR_RW, co_storage_hook, NULL),
    OD_NUMBER(OD_MLX(0x1011, 0), count1_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1011, 1), pump_storage_st.restore_u32, OD_ATTR_RW, co_storage_hook, NULL),
    OD_NUMBER_HOOK(OD_MLX(0x1012, 0), pump_time_st.cob_id_u32, OD_ATTR_RW | OD_ATTR_STORE, co_time_hook, NULL),
    OD_NUMBER_HOOK(OD_MLX(0x1014, 0), pump_emcy_st.par_st.cob_id_u32, OD_ATTR_RW | OD_ATTR_STORE, co_emcy_par_hook, &pump_emcy_st),
    OD_NUMBER(OD_MLX(0x1015, 0), pump_emcy_st.par_st.inhibit_100us_u16, OD_ATTR_RW | OD_ATTR_STORE),
    OD_NUMBER(OD_MLX(0x1016, 0), count2_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1016, 1), pump_heartbeat_ast[0].watch_u32, OD_ATTR_RW | OD_ATTR_STORE, co_heartbeat_hook, &pump_heartbeat_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1016, 2), pump_heartbeat_ast[1].watch_u32, OD_ATTR_RW | OD_ATTR_STORE, co_heartbeat_hook, &pump_heartbeat_ast[1]),
    OD_NUMBER(OD_MLX(0x1017, 0), pump_node_st.comm_st.heartbeat_ms_u16, OD_ATTR_RW | OD_ATTR_STORE),
    OD_NUMBER(OD_MLX(0x1018, 0), count4_cu8, OD_ATTR_READ),
    OD_NUMBER(OD_MLX(0x1018, 1), pump_node_st.comm_st.identity_au32[0], OD_ATTR_READ),
    OD_NUMBER(OD_MLX(0x1018, 2), pump_node_st.comm_st.identity_au32[1], OD_ATTR_READ),
    OD_NUMBER(OD_MLX(0x1018, 3), pump_node_st.comm_st.identity_au32[2], OD_ATTR_READ),
    OD_NUMBER(OD_MLX(0x1018, 4), pump_node_st.comm_st.identity_au32[3], OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1019, 0), pump_sync_st.par_st.overflow_u8, OD_ATTR_RW | OD_ATTR_STORE, co_sync_par_hook, &pump_sync_st),
    OD_NUMBER(OD_MLX(0x1029, 0), count1_cu8, OD_ATTR_READ),
    OD_NUMBER(OD_MLX(0x1029, 1), pump_node_st.comm_st.error_behaviour_u8, OD_ATTR_RW | OD_ATTR_STORE),
    OD_NUMBER(OD_MLX(0x1200, 0), count2_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1200, 1), pump_node_st.sdo_st.par_st.cob_client_u32, OD_ATTR_READ, sdo_par_hook, NULL),
    OD_NUMBER_HOOK(OD_MLX(0x1200, 2), pump_node_st.sdo_st.par_st.cob_server_u32, OD_ATTR_READ, sdo_par_hook, NULL),
    OD_NUMBER(OD_MLX(0x1201, 0), count3_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1201, 1), pump_sdo_servers_ast[0].par_st.cob_client_u32, OD_ATTR_RW, sdo_par_hook, NULL),
    OD_NUMBER_HOOK(OD_MLX(0x1201, 2), pump_sdo_servers_ast[0].par_st.cob_server_u32, OD_ATTR_RW, sdo_par_hook, NULL),
    OD_NUMBER_HOOK(OD_MLX(0x1201, 3), pump_sdo_servers_ast[0].par_st.node_id_u8, OD_ATTR_RW, sdo_par_hook, NULL),
    OD_NUMBER(OD_MLX(0x1400, 0), count5_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1400, 1), pump_rpdo_ast[0].par_st.cob_id_u32, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1400, 2), pump_rpdo_ast[0].par_st.type_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1400, 5), pump_rpdo_ast[0].par_st.event_ms_u16, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER(OD_MLX(0x1401, 0), count5_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1401, 1), pump_rpdo_ast[1].par_st.cob_id_u32, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1401, 2), pump_rpdo_ast[1].par_st.type_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1401, 5), pump_rpdo_ast[1].par_st.event_ms_u16, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1600, 0), pump_rpdo_ast[0].par_st.map_count_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1600, 1), pump_rpdo_ast[0].par_st.map_au32[0], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1600, 2), pump_rpdo_ast[0].par_st.map_au32[1], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1600, 3), pump_rpdo_ast[0].par_st.map_au32[2], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1600, 4), pump_rpdo_ast[0].par_st.map_au32[3], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1600, 5), pump_rpdo_ast[0].par_st.map_au32[4], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1600, 6), pump_rpdo_ast[0].par_st.map_au32[5], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1600, 7), pump_rpdo_ast[0].par_st.map_au32[6], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1600, 8), pump_rpdo_ast[0].par_st.map_au32[7], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1601, 0), pump_rpdo_ast[1].par_st.map_count_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1601, 1), pump_rpdo_ast[1].par_st.map_au32[0], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1601, 2), pump_rpdo_ast[1].par_st.map_au32[1], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1601, 3), pump_rpdo_ast[1].par_st.map_au32[2], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1601, 4), pump_rpdo_ast[1].par_st.map_au32[3], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1601, 5), pump_rpdo_ast[1].par_st.map_au32[4], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1601, 6), pump_rpdo_ast[1].par_st.map_au32[5], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1601, 7), pump_rpdo_ast[1].par_st.map_au32[6], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1601, 8), pump_rpdo_ast[1].par_st.map_au32[7], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_rpdo_ast[1]),
    OD_NUMBER(OD_MLX(0x1800, 0), count6_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1800, 1), pump_tpdo_ast[0].par_st.cob_id_u32, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1800, 2), pump_tpdo_ast[0].par_st.type_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1800, 3), pump_tpdo_ast[0].par_st.inhibit_100us_u16, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1800, 5), pump_tpdo_ast[0].par_st.event_ms_u16, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1800, 6), pump_tpdo_ast[0].par_st.sync_start_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER(OD_MLX(0x1801, 0), count6_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1801, 1), pump_tpdo_ast[1].par_st.cob_id_u32, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1801, 2), pump_tpdo_ast[1].par_st.type_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1801, 3), pump_tpdo_ast[1].par_st.inhibit_100us_u16, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1801, 5), pump_tpdo_ast[1].par_st.event_ms_u16, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1801, 6), pump_tpdo_ast[1].par_st.sync_start_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER(OD_MLX(0x1802, 0), count6_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x1802, 1), pump_tpdo_ast[2].par_st.cob_id_u32, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1802, 2), pump_tpdo_ast[2].par_st.type_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1802, 3), pump_tpdo_ast[2].par_st.inhibit_100us_u16, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1802, 5), pump_tpdo_ast[2].par_st.event_ms_u16, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1802, 6), pump_tpdo_ast[2].par_st.sync_start_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1A00, 0), pump_tpdo_ast[0].par_st.map_count_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1A00, 1), pump_tpdo_ast[0].par_st.map_au32[0], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1A00, 2), pump_tpdo_ast[0].par_st.map_au32[1], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1A00, 3), pump_tpdo_ast[0].par_st.map_au32[2], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1A00, 4), pump_tpdo_ast[0].par_st.map_au32[3], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1A00, 5), pump_tpdo_ast[0].par_st.map_au32[4], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1A00, 6), pump_tpdo_ast[0].par_st.map_au32[5], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1A00, 7), pump_tpdo_ast[0].par_st.map_au32[6], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1A00, 8), pump_tpdo_ast[0].par_st.map_au32[7], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[0]),
    OD_NUMBER_HOOK(OD_MLX(0x1A01, 0), pump_tpdo_ast[1].par_st.map_count_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1A01, 1), pump_tpdo_ast[1].par_st.map_au32[0], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1A01, 2), pump_tpdo_ast[1].par_st.map_au32[1], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1A01, 3), pump_tpdo_ast[1].par_st.map_au32[2], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1A01, 4), pump_tpdo_ast[1].par_st.map_au32[3], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1A01, 5), pump_tpdo_ast[1].par_st.map_au32[4], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1A01, 6), pump_tpdo_ast[1].par_st.map_au32[5], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1A01, 7), pump_tpdo_ast[1].par_st.map_au32[6], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1A01, 8), pump_tpdo_ast[1].par_st.map_au32[7], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[1]),
    OD_NUMBER_HOOK(OD_MLX(0x1A02, 0), pump_tpdo_ast[2].par_st.map_count_u8, OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1A02, 1), pump_tpdo_ast[2].par_st.map_au32[0], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1A02, 2), pump_tpdo_ast[2].par_st.map_au32[1], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1A02, 3), pump_tpdo_ast[2].par_st.map_au32[2], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1A02, 4), pump_tpdo_ast[2].par_st.map_au32[3], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1A02, 5), pump_tpdo_ast[2].par_st.map_au32[4], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1A02, 6), pump_tpdo_ast[2].par_st.map_au32[5], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1A02, 7), pump_tpdo_ast[2].par_st.map_au32[6], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_NUMBER_HOOK(OD_MLX(0x1A02, 8), pump_tpdo_ast[2].par_st.map_au32[7], OD_ATTR_RW | OD_ATTR_STORE, co_pdo_par_hook, &pump_tpdo_ast[2]),
    OD_DOMAIN(OD_MLX(0x1F50, 0), OD_ATTR_RW, pump_program, NULL),
    OD_NUMBER(OD_MLX(0x2100, 0), count2_cu8, OD_ATTR_READ),
    OD_NUMBER_HOOK(OD_MLX(0x2100, 1), pump_od_st.set_points_speed_s16, OD_ATTR_RW | OD_ATTR_MAPPABLE, od_limits_hook, (void *)&limits_2100_1_cst),
    OD_NUMBER(OD_MLX(0x2100, 2), pump_od_st.set_points_pressure_f32, OD_ATTR_RW | OD_ATTR_STORE | OD_ATTR_MAPPABLE),
    OD_NUMBER(OD_MLX(0x2101, 0), count3_cu8, OD_ATTR_READ),
    OD_NUMBER(OD_MLX(0x2101, 1), pump_od_st.actual_values_speed_s16, OD_ATTR_READ | OD_ATTR_MAPPABLE),
    OD_NUMBER(OD_MLX(0x2101, 2), pump_od_st.actual_values_temperature_s16, OD_ATTR_READ | OD_ATTR_MAPPABLE),
    OD_NUMBER(OD_MLX(0x2101, 3), pump_od_st.actual_values_pressure_f32, OD_ATTR_READ | OD_ATTR_MAPPABLE),
    OD_ENTRY_HOOK(OD_MLX(0x2102, 0), pump_od_st.name_of_the_place_ac, OD_ATTR_RW | OD_ATTR_STORE | OD_ATTR_STRING, NULL, NULL),
    OD_NUMBER(OD_MLX(0x2103, 0), pump_od_st.running_time_u64, OD_ATTR_RW | OD_ATTR_PERSISTENT),
    OD_NUMBER_HOOK(OD_MLX(0x2104, 0), pump_od_st.direction_s8, OD_ATTR_RW, od_limits_hook, (void *)&limits_2104_0_cst),
    OD_ENTRY_HOOK(OD_MLX(0x2105, 0), pump_od_st.calibration_table_au8, OD_ATTR_RW, NULL, NULL),
    OD_NUMBER_HOOK(OD_MLX(0x2106, 0), pump_od_st.clear_counters_u8, OD_ATTR_WRITE, pump_on_clear, NULL),
    OD_NUMBER(OD_MLX(0x6000, 0), count1_cu8, OD_ATTR_READ),
    OD_NUMBER(OD_MLX(0x6000, 1), pump_od_st.read_input_8_bit_inputs_u8, OD_ATTR_READ | OD_ATTR_MAPPABLE),
    OD_NUMBER(OD_MLX(0x6200, 0), count1_cu8, OD_ATTR_READ),
    OD_NUMBER(OD_MLX(0x6200, 1), pump_od_st.write_output_8_bit_outputs_u8, OD_ATTR_RW | OD_ATTR_MAPPABLE),
    OD_ENTRY_TERMINATOR
};

object_dictionary_tst pump_dictionary_st = {.objects_ast = entries_cast};

void pump_node_setup(uint8_t node_id_u8)
{
    pump_node_st.config_st.node_id_u8 = node_id_u8;
    pump_node_st.config_st.sdo_timeout_ms_u32 = 1000;
    pump_node_st.services_pst = NULL;
    pump_node_st.config_st.defaults_pst = &comm_cst;
    pump_node_st.config_st.od_pst = &pump_dictionary_st;
    co_sync_add(&pump_node_st, &pump_sync_st, &sync_cst);
    co_emcy_add(&pump_node_st, &pump_emcy_st, &emcy_cst);
    co_time_add(&pump_node_st, &pump_time_st, 0x80000100u, 0);
    co_heartbeat_add(&pump_node_st, &pump_heartbeat_ast[0], 0);
    co_heartbeat_add(&pump_node_st, &pump_heartbeat_ast[1], 0);
    sdo_server_add(&pump_node_st, &pump_sdo_servers_ast[0], &sdo_servers_cast[0]);
    co_rpdo_add(&pump_node_st, &pump_rpdo_ast[0], &rpdo_cast[0]);
    co_rpdo_add(&pump_node_st, &pump_rpdo_ast[1], &rpdo_cast[1]);
    co_tpdo_add(&pump_node_st, &pump_tpdo_ast[0], &tpdo_cast[0]);
    co_tpdo_add(&pump_node_st, &pump_tpdo_ast[1], &tpdo_cast[1]);
    co_tpdo_add(&pump_node_st, &pump_tpdo_ast[2], &tpdo_cast[2]);
    co_lss_slave_add(&pump_node_st, &pump_lss_st, 0x1DD, pump_lss_store);
    pump_node_st.config_st.storage_pst = &pump_storage_st;
}
