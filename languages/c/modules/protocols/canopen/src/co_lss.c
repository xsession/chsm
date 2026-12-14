#include <string.h>
#include "co_lss.h"
#include "co_lss_slave_functions.h"
#include "co_lss_master_functions.h"

/* command specifiers */
#define SWITCH_GLOBAL       0x04
#define CONFIGURE_NODE_ID   0x11
#define CONFIGURE_BITRATE   0x13
#define ACTIVATE_BITRATE    0x15
#define STORE               0x17
#define SELECT              0x40    /* vendor, product, revision, serial */
#define SELECTED            0x44
#define IDENTIFY            0x46    /* vendor, product, revision from, to, serial from, to */
#define IDENTIFY_UNSET      0x4C
#define IDENTIFIED          0x4F
#define UNSET               0x50
#define FAST_SCAN           0x51
#define INQUIRE             0x5A    /* vendor, product, revision, serial, node id */

#define SCAN_CONFIRM        0x80

uint16_t co_lss_kbit(uint8_t index_u8)
{
    static const uint16_t kbit_cau16[] = {1000, 800, 500, 250, 125, 0, 50, 20, 10};

    return (index_u8 < sizeof kbit_cau16 / sizeof kbit_cau16[0]) ? kbit_cau16[index_u8] : 0;
}

/* ---- slave ---- */

void co_lss_slave_add(co_node_tst* node_pst, co_lss_slave_tst* self, uint16_t supported_u16,
                      bool (*store)(co_lss_slave_tst* self, uint8_t node_id_u8, uint16_t kbit_u16))
{
    memset(self, 0, sizeof *self);
    self->supported_u16 = supported_u16;
    self->store = store;
    self->rate_index_u8 = 0xFF;
    self->node_id_u8 = node_pst->config_st.node_id_u8;
    co_service_add(node_pst, &self->super, co_lss_slave_top);
}

static bool from_master(const cevent_tst *e_pst, uint8_t* data_au8)
{
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!co_frame_is(f_pst, CO_LSS_MASTER_ID) || (8 != co_frame_dlc(f_pst))) return false;
    co_frame_data(f_pst, data_au8);
    return true;
}

static void say(co_lss_slave_tst* self, uint8_t command_u8, uint32_t value_u32)
{
    uint8_t data_au8[8] = {command_u8};

    co_put_u32(data_au8 + 1, value_u32);
    co_send_frame(self, CO_LSS_SLAVE_ID, data_au8, 8);
}

static bool without_id(const co_lss_slave_tst* self)
{
    return (CO_NODE(self)->node_id_u8 > 127) && (self->node_id_u8 > 127);
}

static void fast_scan(co_lss_slave_tst* self, const uint8_t* data_au8)
{
    uint8_t bit_u8 = data_au8[5];
    uint8_t part_u8 = data_au8[6];
    uint8_t next_u8 = data_au8[7];

    if (!without_id(self) || (part_u8 > 3) || (next_u8 > 3)) return;

    if (SCAN_CONFIRM == bit_u8)
    {
        self->scan_u8 = 0;
        say(self, IDENTIFIED, 0);
    }
    else if ((bit_u8 < 32) && (part_u8 == self->scan_u8) &&
             (0 == ((CO_NODE(self)->comm_st.identity_au32[part_u8] ^ co_u32(data_au8 + 1)) >> bit_u8)))
    {
        self->scan_u8 = next_u8;
        say(self, IDENTIFIED, 0);
        if ((0 == bit_u8) && (next_u8 < part_u8)) self->mode_u8 = 1;
    }
}

void lss_waiting_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_lss_slave_tst*   self = (co_lss_slave_tst *)_self;
    const uint32_t*     identity_pu32 = CO_NODE(self)->comm_st.identity_au32;
    uint8_t             data_au8[8];
    uint32_t            value_u32;
    uint8_t             step_u8;

    if (!from_master(e_pst, data_au8)) return;
    value_u32 = co_u32(data_au8 + 1);

    if (SWITCH_GLOBAL == data_au8[0])
    {
        self->mode_u8 = data_au8[1];
    }
    else if ((data_au8[0] >= SELECT) && (data_au8[0] < SELECT + 4))
    {
        step_u8 = data_au8[0] - SELECT;
        self->matched_u8 = ((step_u8 == 0) || (step_u8 == self->matched_u8)) && (identity_pu32[step_u8] == value_u32) ? step_u8 + 1 : 0;
        if (4 == self->matched_u8)
        {
            self->matched_u8 = 0;
            self->mode_u8 = 1;
            say(self, SELECTED, 0);
        }
    }
    else if ((data_au8[0] >= IDENTIFY) && (data_au8[0] < IDENTIFY + 6))
    {
        static const uint8_t part_cau8[6] = {0, 1, 2, 2, 3, 3};
        uint32_t             mine_u32;
        bool                 fits_b;

        step_u8 = data_au8[0] - IDENTIFY;
        mine_u32 = identity_pu32[part_cau8[step_u8]];
        fits_b = (step_u8 < 2) ? (mine_u32 == value_u32) : (step_u8 & 1) ? (mine_u32 <= value_u32) : (mine_u32 >= value_u32);
        self->identified_u8 = ((step_u8 == 0) || (step_u8 == self->identified_u8)) && fits_b ? step_u8 + 1 : 0;
        if (6 == self->identified_u8)
        {
            self->identified_u8 = 0;
            say(self, IDENTIFIED, 0);
        }
    }
    else if (IDENTIFY_UNSET == data_au8[0])
    {
        if (without_id(self)) say(self, UNSET, 0);
    }
    else if (FAST_SCAN == data_au8[0])
    {
        fast_scan(self, data_au8);
    }
}

void lss_configuration_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_lss_slave_tst*   self = (co_lss_slave_tst *)_self;
    co_node_tst*        node_pst = CO_NODE(self);
    uint8_t             data_au8[8];

    if (!from_master(e_pst, data_au8)) return;

    switch (data_au8[0])
    {
        case SWITCH_GLOBAL:
            self->mode_u8 = data_au8[1];
            break;

        case CONFIGURE_NODE_ID:
            if (((data_au8[1] >= 1) && (data_au8[1] <= 127)) || (CO_NODE_ID_UNCONFIGURED == data_au8[1]))
            {
                self->node_id_u8 = data_au8[1];
                node_pst->config_st.node_id_u8 = data_au8[1];       /* taken by the next reset communication */
                say(self, CONFIGURE_NODE_ID, 0);
            }
            else
            {
                say(self, CONFIGURE_NODE_ID, 1);
            }
            break;

        case CONFIGURE_BITRATE:
            if ((0 == data_au8[1]) && co_lss_kbit(data_au8[2]) && (self->supported_u16 & (1u << data_au8[2])))
            {
                self->rate_index_u8 = data_au8[2];
                say(self, CONFIGURE_BITRATE, 0);
            }
            else
            {
                say(self, CONFIGURE_BITRATE, 1);
            }
            break;

        case ACTIVATE_BITRATE:
            if (co_lss_kbit(self->rate_index_u8))
            {
                self->delay_ms_u16 = co_u16(data_au8 + 1);
                self->switch_b = true;
            }
            break;

        case STORE:
            say(self, STORE, (NULL == self->store) ? 1 : self->store(self, self->node_id_u8, co_lss_kbit(self->rate_index_u8)) ? 0 : 2);
            break;

        case INQUIRE:
        case INQUIRE + 1:
        case INQUIRE + 2:
        case INQUIRE + 3:
            say(self, data_au8[0], node_pst->comm_st.identity_au32[data_au8[0] - INQUIRE]);
            break;

        case INQUIRE + 4:
            say(self, INQUIRE + 4, node_pst->node_id_u8);
            break;

        default:
            break;
    }
}

bool lss_to_configuration(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return 1 == ((co_lss_slave_tst *)_self)->mode_u8;
}

bool lss_to_waiting(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return 0 == ((co_lss_slave_tst *)_self)->mode_u8;
}

/* A node that had no id starts with the one it got. */
void lss_use_node_id(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_lss_slave_tst* self = (co_lss_slave_tst *)_self;

    if ((CO_NODE(self)->node_id_u8 > 127) && (self->node_id_u8 <= 127)) co_node_command(CO_NODE(self), CO_NMT_CMD_RESET_COMM);
    (void)e_pst;
}

bool lss_bitrate_wanted(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_lss_slave_tst *)_self)->switch_b;
}

/* 0: the delay before the switch begins, be silent; 1: use the new rate; after one more delay the node talks again */
void lss_tell_bitrate(chsm_tst *_self, const cevent_tst *e_pst, uint8_t now_u8)
{
    co_lss_slave_tst* self = (co_lss_slave_tst *)_self;

    self->switch_b = false;
    self->timer_u32 = 0;
    self->event_st = (co_lss_event_tst){.super.sig = SIG_CANOPEN_LSS_BITRATE, .op_en = CO_LSS_BITRATE, .ok_b = true,
                                        .kbit_u16 = now_u8 ? co_lss_kbit(self->rate_index_u8) : 0};
    CRF_EMIT(&self->event_st);
    (void)e_pst;
}

void lss_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_lss_slave_tst *)_self)->timer_u32++;
    (void)e_pst;
}

bool lss_delay_over(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_lss_slave_tst *)_self)->timer_u32 >= ((co_lss_slave_tst *)_self)->delay_ms_u16;
}

/* ---- master ---- */

void co_lss_master_add(co_node_tst* node_pst, co_lss_master_tst* self, uint32_t timeout_ms_u32)
{
    memset(self, 0, sizeof *self);
    self->timeout_ms_u32 = timeout_ms_u32;
    co_service_add(node_pst, &self->super, co_lss_master_top);
}

bool co_lss_global(co_lss_master_tst* self, bool configuration_b)
{
    uint8_t data_au8[8] = {SWITCH_GLOBAL, configuration_b};

    return !self->busy_b && co_send_frame(self, CO_LSS_MASTER_ID, data_au8, 8);
}

bool co_lss_activate(co_lss_master_tst* self, uint16_t delay_ms_u16)
{
    uint8_t data_au8[8] = {ACTIVATE_BITRATE};

    co_put_u16(data_au8 + 1, delay_ms_u16);
    return !self->busy_b && co_send_frame(self, CO_LSS_MASTER_ID, data_au8, 8);
}

static bool ask(co_lss_master_tst* self, co_lss_op_ten op_en, uint8_t command_u8, uint8_t first_u8, uint8_t second_u8)
{
    if (self->busy_b) return false;

    memset(self->request_au8, 0, sizeof self->request_au8);
    self->request_au8[0] = command_u8;
    self->request_au8[1] = first_u8;
    self->request_au8[2] = second_u8;
    self->op_en = op_en;
    self->busy_b = true;
    return true;
}

bool co_lss_select(co_lss_master_tst* self, const uint32_t identity_au32[4])
{
    if (!ask(self, CO_LSS_SELECT, SELECT, 0, 0)) return false;
    memcpy(self->identity_au32, identity_au32, sizeof self->identity_au32);
    return true;
}

bool co_lss_set_node_id(co_lss_master_tst* self, uint8_t node_id_u8)    { return ask(self, CO_LSS_NODE_ID, CONFIGURE_NODE_ID, node_id_u8, 0); }
bool co_lss_set_bitrate(co_lss_master_tst* self, uint8_t index_u8)      { return ask(self, CO_LSS_BITRATE, CONFIGURE_BITRATE, 0, index_u8); }
bool co_lss_store(co_lss_master_tst* self)                              { return ask(self, CO_LSS_STORE, STORE, 0, 0); }
bool co_lss_inquire(co_lss_master_tst* self, uint8_t what_u8)           { return ask(self, CO_LSS_INQUIRE, INQUIRE + (what_u8 % 5), 0, 0); }

bool co_lss_scan(co_lss_master_tst* self)
{
    if (!ask(self, CO_LSS_SCAN, FAST_SCAN, 0, 0)) return false;
    memset(self->identity_au32, 0, sizeof self->identity_au32);
    return true;
}

bool lssm_asked(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_lss_master_tst *)_self)->busy_b && (CO_LSS_SCAN != ((co_lss_master_tst *)_self)->op_en);
}

bool lssm_scan_asked(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_lss_master_tst *)_self)->busy_b && (CO_LSS_SCAN == ((co_lss_master_tst *)_self)->op_en);
}

static void send_request(co_lss_master_tst* self)
{
    self->sent_b = co_send_frame(self, CO_LSS_MASTER_ID, self->request_au8, 8);
    self->timer_u32 = 0;
    self->answered_b = false;
}

/* A select is four frames and one answer; everything else one and one. */
static void send_select(co_lss_master_tst* self)
{
    while (self->step_u8 < 4)
    {
        self->request_au8[0] = SELECT + self->step_u8;
        co_put_u32(self->request_au8 + 1, self->identity_au32[self->step_u8]);
        send_request(self);
        if (!self->sent_b) return;
        self->step_u8++;
    }
}

void lssm_ask(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_lss_master_tst* self = (co_lss_master_tst *)_self;

    self->step_u8 = 0;
    self->event_st = (co_lss_event_tst){.super.sig = SIG_CANOPEN_LSS_DONE, .op_en = self->op_en};
    if (CO_LSS_SELECT == self->op_en) send_select(self);
    else send_request(self);
    (void)e_pst;
}

void lssm_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_lss_master_tst* self = (co_lss_master_tst *)_self;

    self->timer_u32++;
    if (!self->sent_b)
    {
        if (CO_LSS_SELECT == self->op_en) send_select(self);
        else send_request(self);
    }
    (void)e_pst;
}

void lssm_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_lss_master_tst*  self = (co_lss_master_tst *)_self;
    uint8_t             data_au8[8];
    uint8_t             wanted_u8 = (CO_LSS_SELECT == self->op_en) ? SELECTED : (CO_LSS_SCAN == self->op_en) ? IDENTIFIED : self->request_au8[0];
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!co_frame_is(f_pst, CO_LSS_SLAVE_ID) || (8 != co_frame_dlc(f_pst))) return;
    co_frame_data(f_pst, data_au8);
    if (wanted_u8 != data_au8[0]) return;

    self->answered_b = true;
    if (CO_LSS_SCAN == self->op_en) return;
    self->event_st.value_u32 = co_u32(data_au8 + 1);
    self->event_st.error_u8 = ((CO_LSS_INQUIRE == self->op_en) || (CO_LSS_SELECT == self->op_en)) ? 0 : data_au8[1];
    self->event_st.ok_b = 0 == self->event_st.error_u8;
}

bool lssm_answered(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_lss_master_tst *)_self)->answered_b;
}

bool lssm_time_over(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_lss_master_tst *)_self)->sent_b && (((co_lss_master_tst *)_self)->timer_u32 >= ((co_lss_master_tst *)_self)->timeout_ms_u32);
}

void lssm_done(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_lss_master_tst* self = (co_lss_master_tst *)_self;

    self->busy_b = false;
    CRF_EMIT(&self->event_st);
    (void)e_pst;
}

/*
 * The scan: is there anybody (step 0)? Then for each part of the identity the bits from 31 down: the candidate has the
 * bit 0; silence means it is 1 (steps 1 to 32). A last question with the whole number (step 33) moves on to the next part.
 */
static void scan_question(co_lss_master_tst* self)
{
    uint8_t next_u8 = self->part_u8;
    uint8_t bit_u8 = (self->step_u8 >= 1 && self->step_u8 <= 32) ? 32 - self->step_u8 : 0;

    if (0 == self->step_u8) bit_u8 = SCAN_CONFIRM;
    if (33 == self->step_u8) next_u8 = (self->part_u8 + 1) & 3;

    self->request_au8[0] = FAST_SCAN;
    co_put_u32(self->request_au8 + 1, self->identity_au32[self->part_u8]);
    self->request_au8[5] = bit_u8;
    self->request_au8[6] = self->part_u8;
    self->request_au8[7] = next_u8;
    send_request(self);
}

void lssm_scan_begin(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_lss_master_tst* self = (co_lss_master_tst *)_self;

    self->step_u8 = 0;
    self->part_u8 = 0;
    self->ended_b = false;
    self->event_st = (co_lss_event_tst){.super.sig = SIG_CANOPEN_LSS_DONE, .op_en = CO_LSS_SCAN};
    scan_question(self);
    (void)e_pst;
}

/* Several devices may answer, so every question gets its full time. */
void lssm_scan_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_lss_master_tst* self = (co_lss_master_tst *)_self;

    lssm_tick(_self, e_pst);
    if (!lssm_time_over(_self, e_pst)) return;

    if ((0 == self->step_u8) || (33 == self->step_u8))
    {
        if (!self->answered_b)
        {
            self->ended_b = true;
            return;
        }
        if (33 == self->step_u8)
        {
            if (3 == self->part_u8)
            {
                self->event_st.ok_b = true;
                self->ended_b = true;
                return;
            }
            self->part_u8++;
            self->step_u8 = 0;
        }
    }
    else if (!self->answered_b)
    {
        self->identity_au32[self->part_u8] |= 1ul << (32 - self->step_u8);
    }
    self->step_u8++;
    scan_question(self);
}

bool lssm_scan_ended(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_lss_master_tst *)_self)->ended_b;
}
