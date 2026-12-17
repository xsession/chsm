/*
 * Two nodes on a bus in memory: the sample device of pump.eds (its dictionary is made by tools/co_od.py) and a master.
 * Frames can be lost on purpose, and everything that was sent is kept, so a test can look at the bus.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "unity_fixture.h"
#include "co_master.h"
#include "sdo_common.h"
#include "pump_od.h"

TEST_GROUP(sv);

#define PUMP_ID     5
#define DESK_ID     1

typedef struct wire_tst
{
    uint16_t        id_u16;
    bool            rtr_b;
    uint8_t         dlc_u8;
    uint8_t         data_au8[8];
    const void*     from_pv;
    uint32_t        ms_u32;
} wire_tst;

typedef union note_tun
{
    cevent_tst                  super;
    co_nmt_event_tst            nmt_st;
    co_pdo_event_tst            pdo_st;
    co_sync_event_tst           sync_st;
    co_emcy_event_tst           emcy_st;
    co_time_event_tst           time_st;
    co_lss_event_tst            lss_st;
    co_remote_event_tst         remote_st;
    co_sdo_client_event_tst     sdo_st;
} note_tun;

static wire_tst                 bus_ast[8192];
static uint32_t                 bus_count_u32, bus_done_u32, now_u32;
static struct {const void* from_pv; note_tun event_un;} notes_ast[512];
static uint32_t                 note_count_u32;
static bool                     pump_dead_b;
static bool                     (*loses_pft)(const wire_tst* frame_pst);

/* the master */
static co_node_tst              desk_st;
static co_sdo_client_tst        client_st;
static co_lss_master_tst        lss_master_st;
static co_heartbeat_tst         watch_st;
static co_emcy_tst              desk_emcy_st;
static co_remote_tst            remote_st;
static bool                     with_remote_b;
static const cevent_tst*        desk_queue_apst[8], *pump_queue_apst[8];   /* not used: the test dispatches itself */
static const od_entry_tst       desk_entries_cast[] = {OD_ENTRY_TERMINATOR};
static object_dictionary_tst    desk_od_st = {.objects_ast = desk_entries_cast};

/* what pump_od.c wants from the application */
static uint8_t                  image_au8[1024], flash_au8[1024], program_au8[4096];
static uint32_t                 flash_size_u32, program_size_u32, program_got_u32, cleared_u32;
static uint8_t                  lss_stored_au8[3];

static bool flash_write(co_storage_tst* self, const uint8_t* image_pu8, uint32_t size_u32)
{
    (void)self;
    memcpy(flash_au8, image_pu8, size_u32);
    flash_size_u32 = size_u32;
    return true;
}

static uint32_t flash_read(co_storage_tst* self, uint8_t* image_pu8, uint32_t capacity_u32)
{
    (void)self;
    memcpy(image_pu8, flash_au8, flash_size_u32 < capacity_u32 ? flash_size_u32 : capacity_u32);
    return flash_size_u32;
}

co_storage_tst pump_storage_st = {.write = flash_write, .read = flash_read, .buffer_pu8 = image_au8, .buffer_size_u32 = sizeof image_au8,
                                  .store_u32 = 1, .restore_u32 = 1};

bool pump_lss_store(co_lss_slave_tst* self, uint8_t node_id_u8, uint16_t kbit_u16)
{
    (void)self;
    lss_stored_au8[0] = node_id_u8;
    co_put_u16(lss_stored_au8 + 1, kbit_u16);
    return true;
}

uint32_t pump_on_clear(od_access_tst* access_pst)
{
    if (OD_OP_WRITTEN == access_pst->op_en) cleared_u32++;
    return 0;
}

uint32_t pump_program(od_access_tst* access_pst)
{
    switch (access_pst->op_en)
    {
        case OD_OP_READ:            access_pst->size_u32 = program_size_u32; break;
        case OD_OP_DOMAIN_READ:     memcpy(access_pst->data_pu8, program_au8 + access_pst->offset_u32, access_pst->size_u32); break;
        case OD_OP_DOMAIN_WRITE:
            if (access_pst->offset_u32 + access_pst->size_u32 > sizeof program_au8) return CO_SDO_ABORT_OUT_OF_MEMORY;
            memcpy(program_au8 + access_pst->offset_u32, access_pst->data_pu8, access_pst->size_u32);
            break;
        case OD_OP_DOMAIN_END:      program_got_u32 = access_pst->size_u32; break;
        default:                    break;
    }
    return 0;
}

/* ---- the bus ---- */

static void node_send(chsm_tst* self, const cevent_tst* e_pst)
{
    if (SIG_CAN_FRAME == e_pst->sig)
    {
        const can_frame_tst*    f_pst = (const can_frame_tst *)e_pst;
        wire_tst*               w_pst;

        /* long transfers: the log begins again once all of it has been delivered */
        if ((bus_count_u32 > sizeof bus_ast / sizeof bus_ast[0] - 64) && (bus_done_u32 == bus_count_u32)) bus_count_u32 = bus_done_u32 = 0;
        w_pst = &bus_ast[bus_count_u32++];

        TEST_ASSERT_LESS_THAN_UINT32(sizeof bus_ast / sizeof bus_ast[0], bus_count_u32);
        *w_pst = (wire_tst){.id_u16 = co_frame_id(f_pst), .rtr_b = co_frame_rtr(f_pst), .dlc_u8 = co_frame_dlc(f_pst), .from_pv = self, .ms_u32 = now_u32};
        co_frame_data(f_pst, w_pst->data_au8);
        CRF_GC(e_pst);
    }
    else
    {
        size_t size = sizeof(cevent_tst);

        switch (e_pst->sig)
        {
            case SIG_CANOPEN_NMT_STATE: case SIG_CANOPEN_HEARTBEAT:     size = sizeof(co_nmt_event_tst); break;
            case SIG_CANOPEN_SYNC:                                      size = sizeof(co_sync_event_tst); break;
            case SIG_CANOPEN_TIME:                                      size = sizeof(co_time_event_tst); break;
            case SIG_CANOPEN_RPDO: case SIG_CANOPEN_RPDO_LATE:          size = sizeof(co_pdo_event_tst); break;
            case SIG_CANOPEN_EMCY:                                      size = sizeof(co_emcy_event_tst); break;
            case SIG_CANOPEN_SDO_DONE:                                  size = sizeof(co_sdo_client_event_tst); break;
            case SIG_CANOPEN_REMOTE:                                    size = sizeof(co_remote_event_tst); break;
            case SIG_CANOPEN_LSS_BITRATE: case SIG_CANOPEN_LSS_DONE:    size = sizeof(co_lss_event_tst); break;
        }
        TEST_ASSERT_LESS_THAN_UINT32(sizeof notes_ast / sizeof notes_ast[0], note_count_u32);
        notes_ast[note_count_u32].from_pv = self;
        memcpy(&notes_ast[note_count_u32++].event_un, e_pst, size);
    }
}

static void deliver(void)
{
    while (bus_done_u32 < bus_count_u32)
    {
        const wire_tst* w_pst = &bus_ast[bus_done_u32++];
        can_frame_tst   frame_st = {.super.sig = SIG_CAN_FRAME, .header_un = CAN_HDR(w_pst->id_u16, w_pst->rtr_b, w_pst->dlc_u8)};

        if (getenv("CO_TRACE"))
        {
            printf("\n%5u %03X%s", (unsigned)w_pst->ms_u32, w_pst->id_u16, w_pst->rtr_b ? " r" : "");
            for (uint8_t i = 0; i < w_pst->dlc_u8; i++) printf(" %02X", w_pst->data_au8[i]);
        }
        if (loses_pft && loses_pft(w_pst)) continue;
        frame_st.mdl_un.all_u32 = co_u32(w_pst->data_au8);
        frame_st.mdh_un.all_u32 = co_u32(w_pst->data_au8 + 4);
        if (w_pst->from_pv != &desk_st) chsm_dispatch(&desk_st.super, &frame_st.super);
        if ((w_pst->from_pv != &pump_node_st) && !pump_dead_b) chsm_dispatch(&pump_node_st.super, &frame_st.super);
    }
}

static void ms(uint32_t count_u32)
{
    static const cevent_tst tick_st = {.sig = SIG_SYS_TICK_1ms};

    deliver();
    while (count_u32--)
    {
        now_u32++;
        chsm_dispatch(&desk_st.super, &tick_st);
        if (!pump_dead_b) chsm_dispatch(&pump_node_st.super, &tick_st);
        deliver();
    }
}

static void forget(void)
{
    bus_count_u32 = bus_done_u32 = note_count_u32 = 0;
}

/* a frame of somebody else */
static void inject(uint16_t id_u16, bool rtr_b, uint8_t dlc_u8, const uint8_t* data_pu8)
{
    wire_tst* w_pst = &bus_ast[bus_count_u32++];

    *w_pst = (wire_tst){.id_u16 = id_u16, .rtr_b = rtr_b, .dlc_u8 = dlc_u8, .ms_u32 = now_u32};
    if (data_pu8) memcpy(w_pst->data_au8, data_pu8, dlc_u8);
    deliver();
}

static const wire_tst* sent(uint16_t id_u16, uint32_t nth_u32)
{
    for (uint32_t i = 0; i < bus_count_u32; i++)
    {
        if ((bus_ast[i].id_u16 == id_u16) && bus_ast[i].from_pv && !bus_ast[i].rtr_b && (0 == nth_u32--)) return &bus_ast[i];
    }
    return NULL;
}

static uint32_t sent_count(uint16_t id_u16)
{
    uint32_t count_u32 = 0;

    while (sent(id_u16, count_u32)) count_u32++;
    return count_u32;
}

static const note_tun* note(const void* from_pv, signal_t sig, uint32_t nth_u32)
{
    for (uint32_t i = 0; i < note_count_u32; i++)
    {
        if ((notes_ast[i].from_pv == from_pv) && (notes_ast[i].event_un.super.sig == sig) && (0 == nth_u32--)) return &notes_ast[i].event_un;
    }
    return NULL;
}

static void nmt(uint8_t command_u8)
{
    TEST_ASSERT_TRUE(co_nmt_send(&desk_st, command_u8, PUMP_ID));
    ms(1);
}

static uint32_t finish(void)
{
    for (uint32_t i = 0; co_sdo_client_busy(&client_st); i++)
    {
        TEST_ASSERT_LESS_THAN_UINT32(5000, i);
        ms(1);
    }
    return client_st.abort_u32;
}

static uint32_t sdo_write(uint16_t index_u16, uint8_t sub_u8, uint32_t value_u32, uint8_t size_u8)
{
    uint8_t data_au8[4];

    co_put_u32(data_au8, value_u32);
    TEST_ASSERT_TRUE(co_sdo_write(&client_st, PUMP_ID, OD_MLX(index_u16, sub_u8), data_au8, size_u8, false));
    return finish();
}

static uint32_t sdo_read(uint16_t index_u16, uint8_t sub_u8)
{
    uint8_t data_au8[4] = {0};

    TEST_ASSERT_TRUE(co_sdo_read(&client_st, PUMP_ID, OD_MLX(index_u16, sub_u8), data_au8, 4, false));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    return co_u32(data_au8);
}

static uint32_t sdo_read_abort(uint16_t index_u16, uint8_t sub_u8)
{
    uint8_t data_au8[4];

    TEST_ASSERT_TRUE(co_sdo_read(&client_st, PUMP_ID, OD_MLX(index_u16, sub_u8), data_au8, 4, false));
    return finish();
}

static void start(uint8_t pump_id_u8)
{
    static const co_emcy_par_tst    emcy_cst = {CO_COB(CO_EMCY), 0, NULL, 0, true};
    static const sdo_par_tst        sdo_cst = {CO_COB_INVALID, CO_COB_INVALID, 0};
    static const co_comm_tst        comm_cst = {.error_behaviour_u8 = 1};

    memset(&desk_st, 0, sizeof desk_st);
    chsm_ctor(&desk_st.super, co_node_top, desk_queue_apst, 4, 4);
    desk_st.super.send = node_send;
    desk_st.config_st = (co_node_cfg_tst){.node_id_u8 = DESK_ID, .sdo_timeout_ms_u32 = 1000, .od_pst = &desk_od_st, .defaults_pst = &comm_cst};
    co_sdo_client_add(&desk_st, &client_st, &sdo_cst, 200);
    co_lss_master_add(&desk_st, &lss_master_st, 10);
    co_heartbeat_add(&desk_st, &watch_st, 0);
    co_emcy_add(&desk_st, &desk_emcy_st, &emcy_cst);
    if (with_remote_b) co_remote_add(&desk_st, &remote_st, remote_st.config_pst, &client_st);

    memset(&pump_node_st, 0, sizeof pump_node_st);
    chsm_ctor(&pump_node_st.super, co_node_top, pump_queue_apst, 4, 4);
    pump_node_st.super.send = node_send;
    pump_node_setup(pump_id_u8);

    chsm_init(&desk_st.super);
    chsm_init(&pump_node_st.super);
    deliver();
}

static void begin(void)
{
    start(PUMP_ID);
    ms(1);
    forget();
}

static void begin_operational(void)
{
    begin();
    nmt(CO_NMT_CMD_START);
    ms(20);
    forget();
}

static pump_od_tst fresh_st;

TEST_SETUP(sv)
{
    static bool kept_b;

    static uint8_t      pool_au8[64 * 32];
    static cpool_tst    pool_ast[1];
    static chsm_tst*    none_apst[] = {NULL};

    /* frames live only while they are sent: a small pool of its own */
    memset(pool_ast, 0, sizeof pool_ast);
    cpool_init(pool_ast, pool_au8, 64, 32);
    crf_init(&crf, none_apst, pool_ast, 1);
    if (!kept_b) fresh_st = pump_od_st;
    kept_b = true;
    pump_od_st = fresh_st;
    pump_dead_b = false;
    with_remote_b = false;
    loses_pft = NULL;
    flash_size_u32 = cleared_u32 = program_size_u32 = program_got_u32 = now_u32 = 0;
    forget();
}

TEST_TEAR_DOWN(sv)
{
}

/* ---- NMT, boot-up, heartbeat, guarding ---- */

/* A node without a master (the master itself, say) is operational right after its boot-up, and again after a reset. */
TEST(sv, start_by_itself)
{
    start(PUMP_ID);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, desk_st.nmt_state_u8);

    desk_st.config_st.start_by_itself_b = true;
    co_nmt_send(&desk_st, CO_NMT_CMD_RESET_COMM, DESK_ID);
    ms(2);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, desk_st.nmt_state_u8);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, pump_node_st.nmt_state_u8);
    co_nmt_send(&desk_st, CO_NMT_CMD_PREOP, DESK_ID);
    ms(2);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, desk_st.nmt_state_u8);
    ms(10);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, desk_st.nmt_state_u8);

    memset(&desk_st, 0, sizeof desk_st);
    chsm_ctor(&desk_st.super, co_node_top, desk_queue_apst, 4, 4);
    desk_st.super.send = node_send;
    desk_st.config_st = (co_node_cfg_tst){.node_id_u8 = DESK_ID, .sdo_timeout_ms_u32 = 1000, .od_pst = &desk_od_st, .start_by_itself_b = true};
    chsm_init(&desk_st.super);
    ms(2);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, desk_st.nmt_state_u8);
}

TEST(sv, boot_and_states)
{
    const wire_tst* w_pst;

    start(PUMP_ID);
    w_pst = sent(CO_NMT + PUMP_ID, 0);
    TEST_ASSERT_NOT_NULL(w_pst);
    TEST_ASSERT_EQUAL(1, w_pst->dlc_u8);
    TEST_ASSERT_EQUAL_HEX8(0, w_pst->data_au8[0]);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, pump_node_st.nmt_state_u8);

    nmt(CO_NMT_CMD_START);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, pump_node_st.nmt_state_u8);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, note(&pump_node_st, SIG_CANOPEN_NMT_STATE, 0)->nmt_st.state_u8);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, desk_st.nmt_state_u8);

    nmt(CO_NMT_CMD_STOP);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_STOPPED, pump_node_st.nmt_state_u8);
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_TIMEOUT, sdo_read_abort(0x1000, 0));

    nmt(CO_NMT_CMD_PREOP);
    TEST_ASSERT_EQUAL_HEX32(0x00020191, sdo_read(0x1000, 0));

    /* for another node */
    co_nmt_send(&desk_st, CO_NMT_CMD_START, 9);
    ms(1);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, pump_node_st.nmt_state_u8);

    /* for all, the sender too */
    co_nmt_send(&desk_st, CO_NMT_CMD_START, 0);
    ms(1);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, pump_node_st.nmt_state_u8);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, desk_st.nmt_state_u8);

    nmt(CO_NMT_CMD_RESET);
    TEST_ASSERT_NOT_NULL(note(&pump_node_st, SIG_SYS_RESET, 0));
}

TEST(sv, reset_communication_loads_the_defaults)
{
    begin_operational();
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1017, 0, 100, 2));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1800, 2, 254, 1));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x2100, 1, 1234, 2));
    forget();
    nmt(CO_NMT_CMD_RESET_COMM);
    ms(2);
    TEST_ASSERT_EQUAL_HEX8(0, sent(CO_NMT + PUMP_ID, 0)->data_au8[0]);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, pump_node_st.nmt_state_u8);
    TEST_ASSERT_EQUAL(0, sdo_read(0x1017, 0));
    TEST_ASSERT_EQUAL(255, sdo_read(0x1800, 2));
    TEST_ASSERT_EQUAL_HEX32(CO_PDO1_TX + PUMP_ID, sdo_read(0x1800, 1));
    TEST_ASSERT_EQUAL(1234, sdo_read(0x2100, 1));       /* an object of the application stays */
}

TEST(sv, heartbeat)
{
    begin();
    watch_st.watch_u32 = CO_HEARTBEAT_OF(PUMP_ID, 120);
    ms(300);
    TEST_ASSERT_NULL(note(&desk_st, SIG_CANOPEN_HEARTBEAT, 0));      /* not watched before its first one */

    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1017, 0, 50, 2));
    forget();
    ms(500);
    TEST_ASSERT_EQUAL(10, sent_count(CO_NMT + PUMP_ID));
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, sent(CO_NMT + PUMP_ID, 0)->data_au8[0]);
    TEST_ASSERT_EQUAL(50, sent(CO_NMT + PUMP_ID, 3)->ms_u32 - sent(CO_NMT + PUMP_ID, 2)->ms_u32);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, note(&desk_st, SIG_CANOPEN_HEARTBEAT, 0)->nmt_st.state_u8);
    TEST_ASSERT_NULL(note(&desk_st, SIG_CANOPEN_HEARTBEAT, 1));

    nmt(CO_NMT_CMD_START);
    ms(60);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, note(&desk_st, SIG_CANOPEN_HEARTBEAT, 1)->nmt_st.state_u8);

    forget();
    pump_dead_b = true;
    ms(70);
    TEST_ASSERT_NULL(note(&desk_st, SIG_CANOPEN_HEARTBEAT, 0));
    ms(60);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_UNKNOWN, note(&desk_st, SIG_CANOPEN_HEARTBEAT, 0)->nmt_st.state_u8);
    ms(2);
    TEST_ASSERT_EQUAL_HEX16(CO_ERR_GUARDING, co_u16(sent(CO_EMCY + DESK_ID, 0)->data_au8));
    TEST_ASSERT_EQUAL_HEX8(CO_ERR_REG_COMMUNICATION | CO_ERR_REG_GENERIC, desk_emcy_st.error_register_u8);
    TEST_ASSERT_EQUAL(PUMP_ID, sent(CO_EMCY + DESK_ID, 0)->data_au8[3]);

    pump_dead_b = false;
    ms(60);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, note(&desk_st, SIG_CANOPEN_HEARTBEAT, 1)->nmt_st.state_u8);
    TEST_ASSERT_EQUAL_HEX16(0, co_u16(sent(CO_EMCY + DESK_ID, 1)->data_au8));
    TEST_ASSERT_EQUAL_HEX8(0, desk_emcy_st.error_register_u8);
}

TEST(sv, heartbeat_consumer_parameters)
{
    begin_operational();
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1016, 1, CO_HEARTBEAT_OF(9, 100), 4));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_PARAMETER_INCOMPATIBLE, sdo_write(0x1016, 2, CO_HEARTBEAT_OF(9, 50), 4));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_INVALID_VALUE, sdo_write(0x1016, 2, CO_HEARTBEAT_OF(200, 50), 4));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1016, 1, CO_HEARTBEAT_OF(9, 80), 4));
    /* 0x1029: a lost heartbeat makes an operational node pre-operational */
    inject(CO_NMT + 9, false, 1, (const uint8_t[]){CO_NMT_STATE_OPERATIONAL});
    ms(70);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, pump_node_st.nmt_state_u8);
    ms(15);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, pump_node_st.nmt_state_u8);
    TEST_ASSERT_EQUAL_HEX16(CO_ERR_GUARDING, co_u16(sent(CO_EMCY + PUMP_ID, 0)->data_au8));
}

TEST(sv, life_guarding)
{
    begin_operational();
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x100C, 0, 100, 2));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x100D, 0, 3, 1));
    ms(400);
    TEST_ASSERT_NULL(note(&pump_node_st, SIG_CANOPEN_NG_INACTIVE, 0));
    for (uint8_t i = 0; i < 4; i++)
    {
        inject(CO_NMT + PUMP_ID, true, 1, NULL);
        TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL | (i & 1 ? 0x80 : 0), sent(CO_NMT + PUMP_ID, i)->data_au8[0]);
        ms(100);
    }
    TEST_ASSERT_NOT_NULL(note(&pump_node_st, SIG_CANOPEN_NG_ACTIVE, 0));
    ms(250);
    TEST_ASSERT_NOT_NULL(note(&pump_node_st, SIG_CANOPEN_NG_INACTIVE, 0));
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, pump_node_st.nmt_state_u8);
    TEST_ASSERT_EQUAL_HEX16(CO_ERR_GUARDING, co_u16(sent(CO_EMCY + PUMP_ID, 0)->data_au8));
}

/* ---- SDO ---- */

static uint8_t pattern(uint32_t i)
{
    return (uint8_t)(i * 7 + (i >> 8) + 3);
}

static void round_trip(uint32_t size_u32, bool block_b)
{
    static uint8_t out_au8[4096], in_au8[4096];

    forget();
    for (uint32_t i = 0; i < size_u32; i++) out_au8[i] = pattern(i + size_u32);
    memset(program_au8, 0, sizeof program_au8);
    TEST_ASSERT_TRUE(co_sdo_write(&client_st, PUMP_ID, OD_MLX(0x1F50, 0), out_au8, size_u32, block_b));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    TEST_ASSERT_EQUAL(size_u32, program_got_u32);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(out_au8, program_au8, size_u32);

    program_size_u32 = size_u32;
    forget();
    memset(in_au8, 0, sizeof in_au8);
    TEST_ASSERT_TRUE(co_sdo_read(&client_st, PUMP_ID, OD_MLX(0x1F50, 0), in_au8, sizeof in_au8, block_b));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    TEST_ASSERT_EQUAL(size_u32, client_st.size_u32);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(out_au8, in_au8, size_u32);
    forget();
}

static const uint16_t sizes_cau16[] = {1, 2, 3, 4, 5, 6, 7, 8, 13, 14, 15, 48, 49, 50, 98, 111, 112, 113, 224, 889, 890, 2000};

TEST(sv, sdo_segments_of_every_length)
{
    begin();
    for (uint8_t i = 0; i < sizeof sizes_cau16 / 2; i++) round_trip(sizes_cau16[i], false);
}

TEST(sv, sdo_blocks_of_every_length)
{
    begin();
    for (uint8_t i = 0; i < sizeof sizes_cau16 / 2; i++) round_trip(sizes_cau16[i], true);
}

static uint32_t lose_every_u32, lose_count_u32;

/* only segments of a block: in these transfers every other frame has a command byte the test would have to parse */
static bool lose_segments(const wire_tst* w_pst)
{
    uint8_t d0_u8 = w_pst->data_au8[0];
    bool    segment_b = ((CO_SDO_RX + PUMP_ID == w_pst->id_u16) || (CO_SDO_TX + PUMP_ID == w_pst->id_u16)) && (d0_u8 & 0x7F) && ((d0_u8 & 0x7F) <= 16);

    /* at random, one in lose_every_u32: a fixed period could hit the same segment of every block */
    lose_count_u32 = lose_count_u32 * 1103515245u + 12345u;
    return segment_b && (0 == (lose_count_u32 >> 16) % lose_every_u32);
}

TEST(sv, sdo_blocks_with_lost_segments)
{
    begin();
    loses_pft = lose_segments;
    lose_count_u32 = 1;
    for (lose_every_u32 = 3; lose_every_u32 < 23; lose_every_u32++)
    {
        round_trip(700, true);
        round_trip(98, true);
    }
}

static bool answer_wrong_crc(const wire_tst* w_pst)
{
    if ((CO_SDO_RX + PUMP_ID == w_pst->id_u16) && (0xC1 == (w_pst->data_au8[0] & 0xE3))) ((wire_tst *)w_pst)->data_au8[1] ^= 1;
    return false;
}

TEST(sv, sdo_block_crc)
{
    uint8_t data_au8[100];

    begin();
    memset(data_au8, 0x5A, sizeof data_au8);
    loses_pft = answer_wrong_crc;
    TEST_ASSERT_TRUE(co_sdo_write(&client_st, PUMP_ID, OD_MLX(0x1F50, 0), data_au8, sizeof data_au8, true));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_CRC_ERROR, finish());
    TEST_ASSERT_EQUAL(0, program_got_u32);
}

TEST(sv, sdo_variables_and_text)
{
    uint8_t     in_au8[700];
    float       pressure_f32 = 2.25f;
    uint64_t    time_u64 = 0x1122334455667788ull;

    begin();
    TEST_ASSERT_TRUE(co_sdo_read(&client_st, PUMP_ID, OD_MLX(0x1008, 0), in_au8, sizeof in_au8, false));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    TEST_ASSERT_EQUAL(9, client_st.size_u32);
    TEST_ASSERT_EQUAL_STRING_LEN("CHSM pump", in_au8, 9);

    TEST_ASSERT_TRUE(co_sdo_write(&client_st, PUMP_ID, OD_MLX(0x2102, 0), "roof", 4, false));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    TEST_ASSERT_EQUAL_STRING("roof", pump_od_st.name_of_the_place_ac);
    TEST_ASSERT_TRUE(co_sdo_write(&client_st, PUMP_ID, OD_MLX(0x2102, 0), "behind the mill", 15, true));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    TEST_ASSERT_EQUAL_STRING("behind the mill", pump_od_st.name_of_the_place_ac);

    TEST_ASSERT_TRUE(co_sdo_write(&client_st, PUMP_ID, OD_MLX(0x2100, 2), &pressure_f32, 4, false));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    TEST_ASSERT_EQUAL_FLOAT(2.25f, pump_od_st.set_points_pressure_f32);
    TEST_ASSERT_TRUE(co_sdo_write(&client_st, PUMP_ID, OD_MLX(0x2103, 0), &time_u64, 8, false));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    TEST_ASSERT_TRUE(time_u64 == pump_od_st.running_time_u64);

    for (uint16_t i = 0; i < 600; i++) pump_od_st.calibration_table_au8[i] = pattern(i);
    TEST_ASSERT_TRUE(co_sdo_read(&client_st, PUMP_ID, OD_MLX(0x2105, 0), in_au8, sizeof in_au8, true));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pump_od_st.calibration_table_au8, in_au8, 600);

    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x2106, 0, 1, 1));
    TEST_ASSERT_EQUAL(1, cleared_u32);
}

TEST(sv, sdo_refusals)
{
    uint8_t in_au8[10];

    begin();
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_OBJECT_NOT_FOUND, sdo_read_abort(0x5555, 0));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_SUBINDEX_NOT_EXISTS, sdo_read_abort(0x1018, 9));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_WRITE_ONLY_OBJECT, sdo_read_abort(0x2106, 0));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_READ_ONLY_OBJECT, sdo_write(0x1000, 0, 1, 4));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_LENGTH_TOO_HIGH, sdo_write(0x2100, 1, 1, 4));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_LENGTH_TOO_LOW, sdo_write(0x2100, 1, 1, 1));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_VALUE_TOO_HIGH, sdo_write(0x2100, 1, 3001, 2));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_VALUE_TOO_LOW, sdo_write(0x2100, 1, (uint16_t)-3001, 2));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x2100, 1, (uint16_t)-3000, 2));
    TEST_ASSERT_EQUAL(-3000, pump_od_st.set_points_speed_s16);

    /* the buffer of the reader is too small */
    TEST_ASSERT_TRUE(co_sdo_read(&client_st, PUMP_ID, OD_MLX(0x2105, 0), in_au8, sizeof in_au8, false));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_OUT_OF_MEMORY, finish());
    TEST_ASSERT_TRUE(co_sdo_read(&client_st, PUMP_ID, OD_MLX(0x2105, 0), in_au8, sizeof in_au8, true));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_OUT_OF_MEMORY, finish());

    /* one at a time, and the server is free again after every one of these */
    TEST_ASSERT_TRUE(co_sdo_read(&client_st, PUMP_ID, OD_MLX(0x1000, 0), in_au8, 4, false));
    TEST_ASSERT_FALSE(co_sdo_read(&client_st, PUMP_ID, OD_MLX(0x1000, 0), in_au8, 4, false));
    TEST_ASSERT_EQUAL_HEX32(0, finish());

    forget();
    pump_dead_b = true;
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_TIMEOUT, sdo_read_abort(0x1000, 0));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_TIMEOUT, note(&desk_st, SIG_CANOPEN_SDO_DONE, 0)->sdo_st.abort_u32);
}

/* a simple device that knows no blocks */
static bool no_blocks(const wire_tst* w_pst)
{
    if ((CO_SDO_RX + PUMP_ID == w_pst->id_u16) && ((0xC0 == (w_pst->data_au8[0] & 0xE1)) || (0xA0 == (w_pst->data_au8[0] & 0xE3))))
    {
        wire_tst* answer_pst = &bus_ast[bus_count_u32++];

        *answer_pst = (wire_tst){.id_u16 = CO_SDO_TX + PUMP_ID, .dlc_u8 = 8, .data_au8 = {0x80, w_pst->data_au8[1], w_pst->data_au8[2], w_pst->data_au8[3]}};
        co_put_u32(answer_pst->data_au8 + 4, CO_SDO_ABORT_INVALID_COMMAND);
        return true;
    }
    return false;
}

TEST(sv, sdo_client_without_blocks)
{
    begin();
    loses_pft = no_blocks;
    round_trip(300, true);
}

TEST(sv, sdo_second_server)
{
    const uint8_t read_au8[8] = {0x40, 0x00, 0x10, 0x00};

    begin();
    inject(0x640, false, 8, read_au8);
    TEST_ASSERT_NULL(sent(0x5C0, 0));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1201, 1, 0x640, 4));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1201, 2, 0x5C0, 4));
    inject(0x640, false, 8, read_au8);
    ms(1);
    TEST_ASSERT_NOT_NULL(sent(0x5C0, 0));
    TEST_ASSERT_EQUAL_HEX8(0x43, sent(0x5C0, 0)->data_au8[0]);
    TEST_ASSERT_EQUAL_HEX32(0x00020191, co_u32(sent(0x5C0, 0)->data_au8 + 4));
}

/* ---- PDO and SYNC ---- */

static void sync_message(void)
{
    inject(CO_SYNC_BROADCAST_ID, false, 0, NULL);
}

TEST(sv, tpdo_on_events)
{
    const uint16_t id_u16 = CO_PDO1_TX + PUMP_ID;

    begin();
    co_tpdo_request(&pump_tpdo_ast[0]);
    ms(20);
    TEST_ASSERT_EQUAL(0, sent_count(id_u16));       /* not before the node is operational */

    nmt(CO_NMT_CMD_START);
    ms(30);
    forget();
    pump_od_st.read_input_8_bit_inputs_u8 = 0x42;
    co_tpdo_request(&pump_tpdo_ast[0]);
    ms(1);
    TEST_ASSERT_EQUAL(1, sent_count(id_u16));
    TEST_ASSERT_EQUAL(1, sent(id_u16, 0)->dlc_u8);
    TEST_ASSERT_EQUAL_HEX8(0x42, sent(id_u16, 0)->data_au8[0]);

    /* the inhibit time is 10 ms: many requests, the last value wins */
    for (uint8_t i = 0; i < 9; i++)
    {
        pump_od_st.read_input_8_bit_inputs_u8 = i;
        co_tpdo_request(&pump_tpdo_ast[0]);
        ms(1);
    }
    ms(3);
    TEST_ASSERT_EQUAL(2, sent_count(id_u16));
    TEST_ASSERT_EQUAL(8, sent(id_u16, 1)->data_au8[0]);
    TEST_ASSERT_UINT32_WITHIN(1, 10, sent(id_u16, 1)->ms_u32 - sent(id_u16, 0)->ms_u32);

    /* the machine looks for changes itself */
    ms(20);
    pump_tpdo_ast[0].on_change_b = true;
    ms(50);
    TEST_ASSERT_EQUAL(2, sent_count(id_u16));
    pump_od_st.read_input_8_bit_inputs_u8 = 0x99;
    ms(2);
    TEST_ASSERT_EQUAL(3, sent_count(id_u16));

    /* number 3 comes every 100 ms */
    forget();
    ms(1000);
    TEST_ASSERT_UINT32_WITHIN(1, 10, sent_count(CO_PDO3_TX + PUMP_ID));
}

TEST(sv, tpdo_with_sync)
{
    const uint16_t id_u16 = CO_PDO2_TX + PUMP_ID;
    const uint8_t  expected_au8[8] = {0x34, 0x12, 0x00, 0xFF, 0x00, 0x00, 0x80, 0x3F};

    begin_operational();
    pump_od_st.actual_values_speed_s16 = 0x1234;
    pump_od_st.actual_values_temperature_s16 = -256;
    pump_od_st.actual_values_pressure_f32 = 1.0f;
    ms(20);
    TEST_ASSERT_EQUAL(0, sent_count(id_u16));
    sync_message();
    ms(1);
    TEST_ASSERT_EQUAL(1, sent_count(id_u16));
    TEST_ASSERT_EQUAL(8, sent(id_u16, 0)->dlc_u8);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected_au8, sent(id_u16, 0)->data_au8, 8);

    /* type 3: every third one */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 2, 3, 1));
    forget();
    for (uint8_t i = 0; i < 9; i++) sync_message();
    ms(1);
    TEST_ASSERT_EQUAL(3, sent_count(id_u16));

    /* type 0: with the next SYNC after an event */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 2, 0, 1));
    sync_message();
    ms(1);
    forget();
    sync_message();
    sync_message();
    TEST_ASSERT_EQUAL(0, sent_count(id_u16));
    co_tpdo_request(&pump_tpdo_ast[1]);
    ms(2);
    TEST_ASSERT_EQUAL(0, sent_count(id_u16));
    sync_message();
    sync_message();
    TEST_ASSERT_EQUAL(1, sent_count(id_u16));
}

TEST(sv, tpdo_on_remote_request)
{
    const uint16_t id_u16 = CO_PDO2_TX + PUMP_ID;

    begin_operational();
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 2, 253, 1));
    forget();
    pump_od_st.actual_values_speed_s16 = 77;
    inject(id_u16, true, 8, NULL);
    ms(1);
    TEST_ASSERT_EQUAL(1, sent_count(id_u16));
    TEST_ASSERT_EQUAL(77, sent(id_u16, 0)->data_au8[0]);

    /* 252: the values of the last SYNC */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 2, 252, 1));
    pump_od_st.actual_values_speed_s16 = 78;
    sync_message();
    forget();
    pump_od_st.actual_values_speed_s16 = 79;
    inject(id_u16, true, 8, NULL);
    ms(1);
    TEST_ASSERT_EQUAL(1, sent_count(id_u16));
    TEST_ASSERT_EQUAL(78, sent(id_u16, 0)->data_au8[0]);

    /* bit 30: no remote requests */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 1, CO_COB_INVALID | id_u16, 4));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 2, 253, 1));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 1, CO_COB_FLAG30 | id_u16, 4));
    forget();
    inject(id_u16, true, 8, NULL);
    ms(1);
    TEST_ASSERT_EQUAL(0, sent_count(id_u16));
}

TEST(sv, rpdo)
{
    const uint8_t out_au8[3] = {0xA5, 0x10, 0x27};
    const uint8_t pressure_au8[4] = {0x00, 0x00, 0x20, 0x41};

    begin();
    inject(CO_PDO1_RX + PUMP_ID, false, 3, out_au8);
    TEST_ASSERT_EQUAL_HEX8(0, pump_od_st.write_output_8_bit_outputs_u8);

    begin_operational();
    inject(CO_PDO1_RX + PUMP_ID, false, 3, out_au8);
    ms(1);
    TEST_ASSERT_EQUAL_HEX8(0xA5, pump_od_st.write_output_8_bit_outputs_u8);
    TEST_ASSERT_EQUAL(1, note(&pump_node_st, SIG_CANOPEN_RPDO, 0)->pdo_st.number_u16);

    /* number 2 is synchronous: taken at the next SYNC */
    inject(CO_PDO2_RX + PUMP_ID, false, 4, pressure_au8);
    ms(5);
    TEST_ASSERT_EQUAL_FLOAT(1.5f, pump_od_st.set_points_pressure_f32);
    sync_message();
    ms(1);
    TEST_ASSERT_EQUAL_FLOAT(10.0f, pump_od_st.set_points_pressure_f32);
    TEST_ASSERT_EQUAL(2, note(&pump_node_st, SIG_CANOPEN_RPDO, 1)->pdo_st.number_u16);

    /* too short: nothing is written, an emergency is sent */
    forget();
    inject(CO_PDO1_RX + PUMP_ID, false, 2, (const uint8_t[]){1, 2});
    ms(2);
    TEST_ASSERT_EQUAL_HEX8(0xA5, pump_od_st.write_output_8_bit_outputs_u8);
    TEST_ASSERT_EQUAL_HEX16(CO_ERR_PDO_LENGTH, co_u16(sent(CO_EMCY + PUMP_ID, 0)->data_au8));
    inject(CO_PDO1_RX + PUMP_ID, false, 3, out_au8);
    ms(2);
    TEST_ASSERT_EQUAL_HEX16(0, co_u16(sent(CO_EMCY + PUMP_ID, 1)->data_au8));

    /* the deadline */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1400, 5, 50, 2));
    forget();
    inject(CO_PDO1_RX + PUMP_ID, false, 3, out_au8);
    ms(40);
    inject(CO_PDO1_RX + PUMP_ID, false, 3, out_au8);
    ms(40);
    TEST_ASSERT_NULL(note(&pump_node_st, SIG_CANOPEN_RPDO_LATE, 0));
    ms(20);
    TEST_ASSERT_EQUAL(1, note(&pump_node_st, SIG_CANOPEN_RPDO_LATE, 0)->pdo_st.number_u16);
    TEST_ASSERT_NULL(note(&pump_node_st, SIG_CANOPEN_RPDO_LATE, 1));
    TEST_ASSERT_EQUAL_HEX16(CO_ERR_RPDO_TIMEOUT, co_u16(sent(CO_EMCY + PUMP_ID, 0)->data_au8));
}

TEST(sv, pdo_mapping_rules)
{
    const uint32_t  off_u32 = CO_COB_INVALID | (CO_PDO1_RX + PUMP_ID);

    begin_operational();
    /* no change while the PDO exists, nor of a mapped object while the count is not 0 */
    TEST_ASSERT_NOT_EQUAL(0, sdo_write(0x1600, 0, 0, 1));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1400, 1, off_u32, 4));
    TEST_ASSERT_NOT_EQUAL(0, sdo_write(0x1600, 1, 0x21000110, 4));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1600, 0, 0, 1));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_OBJECT_NOT_FOUND, sdo_write(0x1600, 1, 0x55550010, 4));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_CANT_MAP_TO_PDO, sdo_write(0x1600, 1, 0x21010110, 4));  /* read only */
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_CANT_MAP_TO_PDO, sdo_write(0x1600, 1, 0x21040008, 4));  /* not mappable */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1600, 1, 0x00050008, 4));                             /* dummy: skip a byte */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1600, 2, 0x21000110, 4));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1600, 3, 0x21000220, 4));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1600, 4, 0x21000220, 4));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_PDO_LENGTH_LIMIT, sdo_write(0x1600, 0, 4, 1));          /* 11 bytes */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1600, 0, 2, 1));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1400, 1, CO_PDO1_RX + PUMP_ID, 4));

    inject(CO_PDO1_RX + PUMP_ID, false, 3, (const uint8_t[]){0xEE, 0xE8, 0x03});
    ms(1);
    TEST_ASSERT_EQUAL(1000, pump_od_st.set_points_speed_s16);

    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_INVALID_VALUE, sdo_write(0x1400, 2, 245, 1));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_INVALID_VALUE, sdo_write(0x1400, 1, CO_COB_EXTENDED | 0x205, 4));
}

TEST(sv, sync_producer)
{
    begin_operational();
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1019, 0, 5, 1));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 1, CO_COB_INVALID | (CO_PDO2_TX + PUMP_ID), 4));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 6, 3, 1));                         /* begins with SYNC number 3 */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 2, 5, 1));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1801, 1, CO_PDO2_TX + PUMP_ID, 4));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1006, 0, 10000, 4));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_STATE_STORE_ERROR, sdo_write(0x1019, 0, 6, 1));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1005, 0, CO_COB_FLAG30 | 0x80, 4));
    forget();
    ms(200);
    TEST_ASSERT_UINT32_WITHIN(1, 20, sent_count(0x80));
    for (uint8_t i = 0; i < 12; i++) TEST_ASSERT_EQUAL(sent(0x80, i)->data_au8[0] % 5 + 1, sent(0x80, i + 1)->data_au8[0]);
    TEST_ASSERT_EQUAL(10, sent(0x80, 5)->ms_u32 - sent(0x80, 4)->ms_u32);
    /* every fifth, always with number 3 */
    TEST_ASSERT_UINT32_WITHIN(1, 4, sent_count(CO_PDO2_TX + PUMP_ID));
    for (uint8_t i = 0; i < 3; i++)
    {
        const wire_tst* w_pst = sent(CO_PDO2_TX + PUMP_ID, i);

        while (w_pst->id_u16 != 0x80) w_pst--;
        TEST_ASSERT_EQUAL(3, w_pst->data_au8[0]);
    }
}

TEST(sv, sync_consumer)
{
    begin_operational();
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1006, 0, 20000, 4));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1007, 0, 5000, 4));
    sync_message();
    forget();
    TEST_ASSERT_NULL(note(&pump_node_st, SIG_CANOPEN_SYNC, 0));
    for (uint8_t i = 0; i < 5; i++)
    {
        ms(20);
        sync_message();
    }
    TEST_ASSERT_NOT_NULL(note(&pump_node_st, SIG_CANOPEN_SYNC, 4));
    TEST_ASSERT_EQUAL(0, sent_count(CO_EMCY + PUMP_ID));

    /* a synchronous PDO that comes after the window is thrown away */
    ms(10);
    inject(CO_PDO2_RX + PUMP_ID, false, 4, (const uint8_t[]){0, 0, 0x20, 0x41});
    ms(10);
    sync_message();
    ms(1);
    TEST_ASSERT_EQUAL_FLOAT(1.5f, pump_od_st.set_points_pressure_f32);
    inject(CO_PDO2_RX + PUMP_ID, false, 4, (const uint8_t[]){0, 0, 0x20, 0x41});
    ms(19);
    sync_message();
    ms(1);
    TEST_ASSERT_EQUAL_FLOAT(10.0f, pump_od_st.set_points_pressure_f32);

    /* it stops */
    ms(60);
    TEST_ASSERT_EQUAL_HEX16(CO_ERR_COMMUNICATION, co_u16(sent(CO_EMCY + PUMP_ID, 0)->data_au8));
    sync_message();
    ms(2);
    TEST_ASSERT_EQUAL_HEX16(0, co_u16(sent(CO_EMCY + PUMP_ID, 1)->data_au8));
}

/* ---- emergencies, time, storage ---- */

TEST(sv, emergencies)
{
    const uint16_t  id_u16 = CO_EMCY + PUMP_ID;
    const uint8_t   hot_au8[5] = {1, 2, 3, 4, 5}, warm_au8[5] = {2};

    begin();
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1015, 0, 100, 2));       /* 10 ms between two */
    forget();
    co_error_set(&pump_node_st, 0x4210, CO_ERR_REG_TEMPERATURE, hot_au8);
    co_error_set(&pump_node_st, 0x4210, CO_ERR_REG_TEMPERATURE, hot_au8);
    co_error_set(&pump_node_st, 0x4210, CO_ERR_REG_TEMPERATURE, warm_au8);
    co_error_set(&pump_node_st, 0x3110, CO_ERR_REG_VOLTAGE, NULL);
    ms(40);
    TEST_ASSERT_EQUAL(3, sent_count(id_u16));
    TEST_ASSERT_EQUAL_HEX16(0x4210, co_u16(sent(id_u16, 0)->data_au8));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(hot_au8, sent(id_u16, 0)->data_au8 + 3, 5);
    TEST_ASSERT_UINT32_WITHIN(1, 10, sent(id_u16, 1)->ms_u32 - sent(id_u16, 0)->ms_u32);
    TEST_ASSERT_EQUAL_HEX16(0x3110, co_u16(sent(id_u16, 2)->data_au8));
    TEST_ASSERT_EQUAL_HEX32(CO_ERR_REG_GENERIC | CO_ERR_REG_TEMPERATURE | CO_ERR_REG_VOLTAGE, sdo_read(0x1001, 0));

    /* what the master hears */
    TEST_ASSERT_EQUAL_HEX16(0x4210, note(&desk_st, SIG_CANOPEN_EMCY, 0)->emcy_st.code_u16);
    TEST_ASSERT_EQUAL(PUMP_ID, note(&desk_st, SIG_CANOPEN_EMCY, 0)->emcy_st.node_id_u8);

    /* the history, newest first */
    TEST_ASSERT_EQUAL(3, sdo_read(0x1003, 0));
    TEST_ASSERT_EQUAL_HEX32(0x00003110, sdo_read(0x1003, 1));
    TEST_ASSERT_EQUAL_HEX32(0x02014210, sdo_read(0x1003, 3));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_NO_DATA, sdo_read_abort(0x1003, 4));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_INVALID_VALUE, sdo_write(0x1003, 0, 1, 1));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1003, 0, 0, 1));
    TEST_ASSERT_EQUAL(0, sdo_read(0x1003, 0));

    forget();
    co_error_clear(&pump_node_st, 0x4210, 1);
    ms(15);
    TEST_ASSERT_EQUAL_HEX16(0, co_u16(sent(id_u16, 0)->data_au8));
    TEST_ASSERT_EQUAL_HEX8(CO_ERR_REG_GENERIC | CO_ERR_REG_TEMPERATURE | CO_ERR_REG_VOLTAGE, sent(id_u16, 0)->data_au8[2]);
    co_error_clear(&pump_node_st, 0x4210, 2);
    co_error_clear(&pump_node_st, 0x3110, 0);
    ms(30);
    TEST_ASSERT_EQUAL_HEX8(0, pump_emcy_st.error_register_u8);
    TEST_ASSERT_EQUAL(3, sent_count(id_u16));
}

TEST(sv, time_of_day)
{
    const uint8_t   noon_au8[6] = {0x00, 0x2E, 0x93, 0x02, 0x10, 0x3C};     /* 43 200 000 ms, day 15376 */
    const uint8_t   late_au8[6] = {0xFE, 0x5B, 0x26, 0x05, 0x10, 0x3C};     /* 2 ms before midnight */

    begin();
    inject(CO_TIME_BROADCAST_ID, false, 6, noon_au8);
    TEST_ASSERT_EQUAL(43200000, note(&pump_node_st, SIG_CANOPEN_TIME, 0)->time_st.time_st.ms_u32);
    ms(1500);
    TEST_ASSERT_UINT32_WITHIN(1, 43201500, pump_time_st.now_st.ms_u32);
    TEST_ASSERT_EQUAL(15376, pump_time_st.now_st.days_u16);
    inject(CO_TIME_BROADCAST_ID, false, 6, late_au8);
    ms(10);
    TEST_ASSERT_UINT32_WITHIN(1, 8, pump_time_st.now_st.ms_u32);
    TEST_ASSERT_EQUAL(15377, pump_time_st.now_st.days_u16);

    /* as producer */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1012, 0, CO_COB_FLAG30 | CO_TIME_BROADCAST_ID, 4));
    pump_time_st.period_ms_u32 = 500;
    co_time_set(&pump_time_st, (co_time_of_day_tst){.ms_u32 = 1000, .days_u16 = 20000});
    forget();
    ms(1100);
    TEST_ASSERT_UINT32_WITHIN(1, 2, sent_count(CO_TIME_BROADCAST_ID));
    TEST_ASSERT_EQUAL(6, sent(CO_TIME_BROADCAST_ID, 0)->dlc_u8);
    TEST_ASSERT_EQUAL(20000, co_u16(sent(CO_TIME_BROADCAST_ID, 0)->data_au8 + 4));
}

TEST(sv, store_and_restore)
{
    begin();
    TEST_ASSERT_EQUAL(1, sdo_read(0x1010, 1));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1017, 0, 250, 2));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1800, 2, 254, 1));
    TEST_ASSERT_TRUE(co_sdo_write(&client_st, PUMP_ID, OD_MLX(0x2102, 0), "attic", 5, false));
    TEST_ASSERT_EQUAL_HEX32(0, finish());
    pump_od_st.running_time_u64 = 12345678901ull;
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_STORE_ERROR, sdo_write(0x1010, 1, 0x12345678, 4));
    TEST_ASSERT_EQUAL(0, flash_size_u32);
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1010, 1, 0x65766173, 4));     /* "save" */
    TEST_ASSERT_NOT_EQUAL(0, flash_size_u32);

    /* power off and on */
    pump_od_st = fresh_st;
    begin();
    TEST_ASSERT_EQUAL(250, sdo_read(0x1017, 0));
    TEST_ASSERT_EQUAL(254, sdo_read(0x1800, 2));
    TEST_ASSERT_EQUAL_STRING("attic", pump_od_st.name_of_the_place_ac);
    TEST_ASSERT_TRUE(12345678901ull == pump_od_st.running_time_u64);

    /* "load": the defaults are there after the next start, only what is persistent stays */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1011, 1, 0x64616F6C, 4));
    TEST_ASSERT_EQUAL(250, sdo_read(0x1017, 0));
    pump_od_st = fresh_st;
    begin();
    TEST_ASSERT_EQUAL(0, sdo_read(0x1017, 0));
    TEST_ASSERT_EQUAL(255, sdo_read(0x1800, 2));
    TEST_ASSERT_EQUAL_STRING("cellar", pump_od_st.name_of_the_place_ac);
    TEST_ASSERT_TRUE(12345678901ull == pump_od_st.running_time_u64);

    /* a damaged image is not used */
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1017, 0, 250, 2));
    TEST_ASSERT_EQUAL_HEX32(0, sdo_write(0x1010, 1, 0x65766173, 4));
    flash_au8[flash_size_u32 / 2] ^= 0x10;
    pump_od_st = fresh_st;
    begin();
    TEST_ASSERT_EQUAL(0, sdo_read(0x1017, 0));
}

/* ---- LSS ---- */

static const note_tun* lss_done(void)
{
    const note_tun* done_pun = NULL;

    for (uint32_t i = 0; (i < 5000) && !done_pun; i++)
    {
        ms(1);
        done_pun = note(&desk_st, SIG_CANOPEN_LSS_DONE, 0);
    }
    TEST_ASSERT_NOT_NULL(done_pun);
    return done_pun;
}

static const uint32_t pump_identity_cau32[4] = {0, 0x501, 0x10002, 0x12345678};

static void use_new_id(uint8_t node_id_u8)
{
    forget();
    TEST_ASSERT_TRUE(co_lss_set_node_id(&lss_master_st, node_id_u8));
    TEST_ASSERT_TRUE(lss_done()->lss_st.ok_b);
    forget();
    TEST_ASSERT_TRUE(co_lss_store(&lss_master_st));
    TEST_ASSERT_TRUE(lss_done()->lss_st.ok_b);
    TEST_ASSERT_EQUAL(node_id_u8, lss_stored_au8[0]);
    forget();
    TEST_ASSERT_TRUE(co_lss_global(&lss_master_st, false));
    ms(5);
}

TEST(sv, lss_scan_finds_a_device_without_id)
{
    const note_tun* done_pun;

    start(CO_NODE_ID_UNCONFIGURED);
    ms(50);
    TEST_ASSERT_EQUAL(0, sent_count(CO_NMT + 127));
    for (uint32_t i = 0; i < bus_count_u32; i++) TEST_ASSERT_NOT_EQUAL(&pump_node_st, bus_ast[i].from_pv);     /* silent */

    forget();
    TEST_ASSERT_TRUE(co_lss_scan(&lss_master_st));
    done_pun = lss_done();
    TEST_ASSERT_EQUAL(CO_LSS_SCAN, done_pun->lss_st.op_en);
    TEST_ASSERT_TRUE(done_pun->lss_st.ok_b);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(pump_identity_cau32, lss_master_st.identity_au32, 4);

    use_new_id(0x22);
    TEST_ASSERT_EQUAL_HEX8(0, sent(CO_NMT + 0x22, 0)->data_au8[0]);
    TEST_ASSERT_EQUAL(0x22, pump_node_st.node_id_u8);

    /* nobody is left without an id */
    forget();
    TEST_ASSERT_TRUE(co_lss_scan(&lss_master_st));
    TEST_ASSERT_FALSE(lss_done()->lss_st.ok_b);
}

TEST(sv, lss_select_by_identity)
{
    uint32_t        other_au32[4];
    const note_tun* done_pun;

    begin();
    memcpy(other_au32, pump_identity_cau32, sizeof other_au32);
    other_au32[3]++;
    TEST_ASSERT_TRUE(co_lss_select(&lss_master_st, other_au32));
    TEST_ASSERT_FALSE(lss_done()->lss_st.ok_b);
    forget();
    TEST_ASSERT_TRUE(co_lss_set_node_id(&lss_master_st, 9));
    TEST_ASSERT_FALSE(lss_done()->lss_st.ok_b);

    forget();
    TEST_ASSERT_TRUE(co_lss_select(&lss_master_st, pump_identity_cau32));
    TEST_ASSERT_TRUE(lss_done()->lss_st.ok_b);
    forget();
    TEST_ASSERT_TRUE(co_lss_inquire(&lss_master_st, 3));
    TEST_ASSERT_EQUAL_HEX32(0x12345678, lss_done()->lss_st.value_u32);
    forget();
    TEST_ASSERT_TRUE(co_lss_inquire(&lss_master_st, 4));
    TEST_ASSERT_EQUAL_HEX32(PUMP_ID, lss_done()->lss_st.value_u32);
    forget();
    TEST_ASSERT_TRUE(co_lss_set_node_id(&lss_master_st, 200));
    TEST_ASSERT_FALSE(lss_done()->lss_st.ok_b);

    /* 800 kbit/s is not in the list of the device, 125 is */
    forget();
    TEST_ASSERT_TRUE(co_lss_set_bitrate(&lss_master_st, 1));
    done_pun = lss_done();
    TEST_ASSERT_FALSE(done_pun->lss_st.ok_b);
    TEST_ASSERT_EQUAL(1, done_pun->lss_st.error_u8);
    forget();
    TEST_ASSERT_TRUE(co_lss_set_bitrate(&lss_master_st, 4));
    TEST_ASSERT_TRUE(lss_done()->lss_st.ok_b);
    forget();
    TEST_ASSERT_TRUE(co_lss_activate(&lss_master_st, 50));
    ms(60);
    TEST_ASSERT_EQUAL(125, note(&pump_node_st, SIG_CANOPEN_LSS_BITRATE, 1)->lss_st.kbit_u16);
    ms(60);

    /* a node that has an id takes the new one with the next reset communication */
    use_new_id(9);
    TEST_ASSERT_EQUAL(PUMP_ID, pump_node_st.node_id_u8);
    nmt(CO_NMT_CMD_RESET_COMM);
    ms(2);
    TEST_ASSERT_EQUAL(9, pump_node_st.node_id_u8);
    TEST_ASSERT_NOT_NULL(sent(CO_NMT + 9, 0));
}

/* ---- master ---- */

static const co_remote_write_tst writes_cast[] = {{OD_MLX(0x1800, 5), 20, 2}, {OD_MLX(0x2104, 0), 1, 1}};
static const co_remote_write_tst wrong_write_cast[] = {{OD_MLX(0x2104, 0), 5, 1}};

static co_remote_state_ten manage(const co_remote_cfg_tst* config_pst)
{
    memset(&remote_st, 0, sizeof remote_st);
    remote_st.config_pst = config_pst;
    with_remote_b = true;
    start(PUMP_ID);
    ms(300);
    return remote_st.state_en;
}

TEST(sv, master_boots_a_node)
{
    static const co_remote_cfg_tst config_cst = {.node_id_u8 = PUMP_ID, .device_type_u32 = 0x00020191, .identity_au32 = {0, 0x501, 0, 0x12345678},
                                                 .writes_ast = writes_cast, .write_count_u8 = 2, .heartbeat_ms_u16 = 50, .retry_ms_u16 = 100};

    TEST_ASSERT_EQUAL(CO_REMOTE_RUNNING, manage(&config_cst));
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, pump_node_st.nmt_state_u8);
    TEST_ASSERT_EQUAL(1, pump_od_st.direction_s8);
    TEST_ASSERT_EQUAL(20, pump_tpdo_ast[0].par_st.event_ms_u16);
    TEST_ASSERT_EQUAL(50, pump_node_st.comm_st.heartbeat_ms_u16);

    /* gone, and back after a power cycle */
    forget();
    pump_dead_b = true;
    ms(200);
    TEST_ASSERT_EQUAL(CO_REMOTE_LOST, note(&desk_st, SIG_CANOPEN_REMOTE, 0)->remote_st.state_en);
    pump_od_st = fresh_st;
    memset(&pump_node_st, 0, sizeof pump_node_st);
    chsm_ctor(&pump_node_st.super, co_node_top, pump_queue_apst, 4, 4);
    pump_node_st.super.send = node_send;
    pump_node_setup(PUMP_ID);
    pump_dead_b = false;
    chsm_init(&pump_node_st.super);
    ms(600);
    TEST_ASSERT_EQUAL(CO_REMOTE_RUNNING, remote_st.state_en);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, pump_node_st.nmt_state_u8);
    TEST_ASSERT_EQUAL(1, pump_od_st.direction_s8);

    /* so quick that only the boot-up message tells */
    forget();
    nmt(CO_NMT_CMD_RESET_COMM);
    ms(300);
    TEST_ASSERT_EQUAL(CO_REMOTE_RUNNING, remote_st.state_en);
    TEST_ASSERT_EQUAL(20, pump_tpdo_ast[0].par_st.event_ms_u16);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, pump_node_st.nmt_state_u8);
}

TEST(sv, master_with_node_guarding)
{
    static const co_remote_cfg_tst config_cst = {.node_id_u8 = PUMP_ID, .guard_ms_u16 = 50, .life_factor_u8 = 3, .retry_ms_u16 = 100, .wait_for_start_b = true};

    TEST_ASSERT_EQUAL(CO_REMOTE_RUNNING, manage(&config_cst));
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, pump_node_st.nmt_state_u8);
    co_remote_start(&remote_st);
    ms(100);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, pump_node_st.nmt_state_u8);
    ms(1000);
    TEST_ASSERT_EQUAL(CO_REMOTE_RUNNING, remote_st.state_en);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_OPERATIONAL, remote_st.nmt_state_u8);
    TEST_ASSERT_EQUAL_HEX8(0, pump_emcy_st.error_register_u8);
    forget();
    pump_dead_b = true;
    ms(300);
    TEST_ASSERT_EQUAL(CO_REMOTE_LOST, note(&desk_st, SIG_CANOPEN_REMOTE, 0)->remote_st.state_en);
}

TEST(sv, master_refuses_the_wrong_device)
{
    static const co_remote_cfg_tst product_cst = {.node_id_u8 = PUMP_ID, .identity_au32 = {0, 0x502, 0, 0}, .retry_ms_u16 = 100};
    static const co_remote_cfg_tst write_cst = {.node_id_u8 = PUMP_ID, .writes_ast = wrong_write_cast, .write_count_u8 = 1, .retry_ms_u16 = 100};

    TEST_ASSERT_EQUAL(CO_REMOTE_WRONG, manage(&product_cst));
    TEST_ASSERT_EQUAL_HEX32(0x501, remote_st.event_st.value_u32);
    TEST_ASSERT_EQUAL_HEX32(OD_MLX(0x1018, 2), remote_st.event_st.mlx_u32);
    TEST_ASSERT_EQUAL_HEX8(CO_NMT_STATE_PREOP, pump_node_st.nmt_state_u8);

    forget();
    TEST_ASSERT_EQUAL(CO_REMOTE_REFUSED, manage(&write_cst));
    TEST_ASSERT_EQUAL_HEX32(CO_SDO_ABORT_VALUE_TOO_HIGH, remote_st.event_st.value_u32);
    TEST_ASSERT_EQUAL_HEX32(OD_MLX(0x2104, 0), remote_st.event_st.mlx_u32);
}

TEST_GROUP_RUNNER(sv)
{
    RUN_TEST_CASE(sv, start_by_itself);
    RUN_TEST_CASE(sv, boot_and_states);
    RUN_TEST_CASE(sv, reset_communication_loads_the_defaults);
    RUN_TEST_CASE(sv, heartbeat);
    RUN_TEST_CASE(sv, heartbeat_consumer_parameters);
    RUN_TEST_CASE(sv, life_guarding);
    RUN_TEST_CASE(sv, sdo_segments_of_every_length);
    RUN_TEST_CASE(sv, sdo_blocks_of_every_length);
    RUN_TEST_CASE(sv, sdo_blocks_with_lost_segments);
    RUN_TEST_CASE(sv, sdo_block_crc);
    RUN_TEST_CASE(sv, sdo_variables_and_text);
    RUN_TEST_CASE(sv, sdo_refusals);
    RUN_TEST_CASE(sv, sdo_client_without_blocks);
    RUN_TEST_CASE(sv, sdo_second_server);
    RUN_TEST_CASE(sv, tpdo_on_events);
    RUN_TEST_CASE(sv, tpdo_with_sync);
    RUN_TEST_CASE(sv, tpdo_on_remote_request);
    RUN_TEST_CASE(sv, rpdo);
    RUN_TEST_CASE(sv, pdo_mapping_rules);
    RUN_TEST_CASE(sv, sync_producer);
    RUN_TEST_CASE(sv, sync_consumer);
    RUN_TEST_CASE(sv, emergencies);
    RUN_TEST_CASE(sv, time_of_day);
    RUN_TEST_CASE(sv, store_and_restore);
    RUN_TEST_CASE(sv, lss_scan_finds_a_device_without_id);
    RUN_TEST_CASE(sv, lss_select_by_identity);
    RUN_TEST_CASE(sv, master_boots_a_node);
    RUN_TEST_CASE(sv, master_with_node_guarding);
    RUN_TEST_CASE(sv, master_refuses_the_wrong_device);
}
