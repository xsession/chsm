#include <string.h>
#include "canopen.h"
#include "canopen_functions.h"
#include "co_emcy.h"
#include "co_storage.h"

static const cevent_tst sync_st =  {.sig = SIG_I_CANOPEN_SYNC};
static const cevent_tst nmt_st =   {.sig = SIG_I_CANOPEN_NMT};
static const cevent_tst reset_st = {.sig = SIG_I_CANOPEN_RESET};

static void to_services(co_node_tst* self, const cevent_tst* e_pst)
{
    for (co_service_tst* service_pst = self->services_pst; service_pst; service_pst = service_pst->next_pst)
    {
        service_pst->super.state_handler_pft(&service_pst->super, e_pst);
    }
}

/* A service never calls another one: what it raises is passed on when all have had the current event. */
static void deliver(co_node_tst* self, const cevent_tst* e_pst)
{
    to_services(self, e_pst);

    while (self->raised_u8)
    {
        const cevent_tst* raised_pst = (self->raised_u8 & 1) ? &sync_st : (self->raised_u8 & 2) ? &nmt_st : &reset_st;

        self->raised_u8 &= self->raised_u8 - 1;
        to_services(self, raised_pst);
    }
}

void co_raise(co_node_tst* self, signal_t sig)
{
    self->raised_u8 |= 1 << (sig - SIG_I_CANOPEN_SYNC);
}

void co_node_command(co_node_tst* self, uint8_t command_u8)
{
    self->command_u8 = command_u8;
}

bool co_nmt_send(co_node_tst* self, uint8_t command_u8, uint8_t node_id_u8)
{
    uint8_t         data_au8[2] = {command_u8, node_id_u8};
    co_service_tst  from_st = {.node_pst = self, .super = self->sdo_st.super.super};

    if ((node_id_u8 != self->node_id_u8) && !co_send_frame(&from_st, CO_NMT_BROADCAST_ID, data_au8, 2)) return false;
    if ((0 == node_id_u8) || (node_id_u8 == self->node_id_u8)) co_node_command(self, command_u8);

    return true;
}

static void send_bootup(co_node_tst* self)
{
    uint8_t         state_u8 = CO_NMT_STATE_BOOTUP;

    self->bootup_due_b = (self->node_id_u8 <= 127) && !co_send_frame(&self->sdo_st, CO_NMT + self->node_id_u8, &state_u8, 1);
    self->start_due_b = self->config_st.start_by_itself_b;
}

static void load_parameters(co_node_tst* self)
{
    if (self->config_st.defaults_pst)
    {
        self->comm_st = *self->config_st.defaults_pst;
    }
    else
    {
        memset(&self->comm_st, 0, sizeof self->comm_st);
        self->comm_st.guard_time_ms_u16 = self->config_st.guard_time_ms_u16;
        self->comm_st.life_time_factor_u8 = (uint8_t)self->config_st.life_time_factor_u16;
    }

    self->node_id_u8 = self->config_st.node_id_u8;
    self->heartbeat_timer_u32 = 0;
}

void co_node_init(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_node_tst*    self = (co_node_tst *)_self;
    co_service_tst* added_pst = self->services_pst;

    load_parameters(self);

    /* The built in services come first, so a dictionary access is done before the others run. */
    self->services_pst = NULL;
    sdo_server_add(self, &self->sdo_st, NULL);
    co_service_add(self, &self->guarding_st.super, co_guarding_top);
    self->guarding_st.super.next_pst = added_pst;

    self->nmt_state_u8 = CO_NMT_STATE_PREOP;

    to_services(self, e_pst);
    to_services(self, &reset_st);
    co_storage_load(self);
    to_services(self, &nmt_st);
    send_bootup(self);
}

/* Reset communication: the parameters of the communication profile are the stored ones again, or the defaults. */
void co_reset_communication(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_node_tst* self = (co_node_tst *)_self;

    load_parameters(self);
    to_services(self, &reset_st);
    co_storage_load(self);
    self->raised_u8 = 0;
    send_bootup(self);
    (void)e_pst;
}

void co_enter(chsm_tst *_self, const cevent_tst *e_pst, uint8_t state_u8)
{
    co_node_tst* self = (co_node_tst *)_self;

    /* a node that starts by itself goes on from pre-operational after boot-up, as if a master had said so */
    self->command_u8 = ((CO_NMT_STATE_PREOP == state_u8) && self->start_due_b) ? CO_NMT_CMD_START : CO_NMT_CMD_NONE;
    self->start_due_b = false;
    if (self->nmt_state_u8 != state_u8)
    {
        self->nmt_state_u8 = state_u8;
        co_raise(self, SIG_I_CANOPEN_NMT);
        self->nmt_event_st = (co_nmt_event_tst){.super.sig = SIG_CANOPEN_NMT_STATE, .node_id_u8 = self->node_id_u8, .state_u8 = state_u8};
        CRF_EMIT(&self->nmt_event_st);
    }
    (void)e_pst;
}

void co_request_reset(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_node_tst* self = (co_node_tst *)_self;

    self->command_u8 = CO_NMT_CMD_NONE;
    CRF_EMIT(&sys_event_reset_st);
    (void)e_pst;
}

void co_node_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_node_tst* self = (co_node_tst *)_self;
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (co_frame_is(f_pst, CO_NMT_BROADCAST_ID) && (2 == co_frame_dlc(f_pst)))
    {
        uint8_t data_au8[8];

        co_frame_data(f_pst, data_au8);
        if ((0 == data_au8[1]) || (self->node_id_u8 == data_au8[1])) self->command_u8 = data_au8[0];
        return;
    }

    deliver(self, e_pst);
}

void co_node_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_node_tst* self = (co_node_tst *)_self;

    if (self->bootup_due_b)
    {
        send_bootup(self);
    }

    if (self->comm_st.heartbeat_ms_u16 && !self->bootup_due_b && (self->node_id_u8 <= 127) &&
        (++self->heartbeat_timer_u32 >= self->comm_st.heartbeat_ms_u16) &&
        co_send_frame(&self->sdo_st, CO_NMT + self->node_id_u8, &self->nmt_state_u8, 1))
    {
        self->heartbeat_timer_u32 = 0;
    }

    deliver(self, e_pst);
}

bool co_commanded(chsm_tst *_self, const cevent_tst *e_pst, uint8_t command_u8)
{
    (void)e_pst;
    return command_u8 == ((co_node_tst *)_self)->command_u8;
}

bool co_without_node_id(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_node_tst *)_self)->node_id_u8 > 127;
}

void co_command_guarded(co_node_tst* self, uint8_t command_u8)
{
    if (CO_NMT_CMD_NONE == self->command_u8) self->command_u8 = command_u8;
}

/* 0x1029:1: what a communication error does to this node */
static void error_behaviour(co_node_tst* self)
{
    if (2 == self->comm_st.error_behaviour_u8)
    {
        co_command_guarded(self, CO_NMT_CMD_STOP);
    }
    else if ((0 == self->comm_st.error_behaviour_u8) && co_is_operational(self))
    {
        co_command_guarded(self, CO_NMT_CMD_PREOP);
    }
}

void co_error_set(co_node_tst* self, uint16_t code_u16, uint8_t register_u8, const uint8_t* info_pu8)
{
    if ((CO_ERR_GUARDING == code_u16) || (CO_ERR_BUS_OFF_RECOVERED == code_u16)) error_behaviour(self);
    if (self->emcy_pst) co_emcy_set(self->emcy_pst, code_u16, register_u8, info_pu8);
}

void co_error_clear(co_node_tst* self, uint16_t code_u16, uint8_t detail_u8)
{
    if (self->emcy_pst) co_emcy_clear(self->emcy_pst, code_u16, detail_u8);
}

/*
 * Node guarding: the master asks with a remote request, the node answers with its state and a bit that alternates.
 * Life guarding: when the questions stop for guard time x life time factor, the node reports it.
 */
void co_guarding_reset(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_guarding_tst* self = (co_guarding_tst *)_self;

    self->toggle_b = false;
    self->asked_b = false;
    self->timer_u32 = 0;
    (void)e_pst;
}

void co_guarding_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_guarding_tst*    self = (co_guarding_tst *)_self;
    co_node_tst*        node_pst = CO_NODE(self);
    uint8_t             state_u8 = node_pst->nmt_state_u8 | (self->toggle_b ? 0x80 : 0);
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!co_frame_rtr(f_pst) || (co_frame_id(f_pst) != CO_NMT + node_pst->node_id_u8)) return;

    if (co_send_frame(self, CO_NMT + node_pst->node_id_u8, &state_u8, 1)) self->toggle_b = !self->toggle_b;
    self->asked_b = true;
    self->timer_u32 = 0;
}

void co_guarding_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_guarding_tst *)_self)->timer_u32++;
    (void)e_pst;
}

bool co_guarding_asked(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_guarding_tst *)_self)->asked_b;
}

bool co_guarding_silent(chsm_tst *_self, const cevent_tst *e_pst)
{
    const co_guarding_tst*  self = (co_guarding_tst *)_self;
    const co_comm_tst*      comm_pst = &CO_NODE(self)->comm_st;
    uint32_t                life_u32 = (uint32_t)comm_pst->guard_time_ms_u16 * comm_pst->life_time_factor_u8;

    (void)e_pst;
    return life_u32 && (self->timer_u32 >= life_u32);
}

void co_guarding_begins(chsm_tst *self, const cevent_tst *e_pst)
{
    static const cevent_tst active_st = {.sig = SIG_CANOPEN_NG_ACTIVE};

    co_error_clear(CO_NODE(self), CO_ERR_GUARDING, 0);
    CRF_EMIT(&active_st);
    (void)e_pst;
}

void co_guarding_lost(chsm_tst *_self, const cevent_tst *e_pst)
{
    static const cevent_tst inactive_st = {.sig = SIG_CANOPEN_NG_INACTIVE};
    co_guarding_tst*        self = (co_guarding_tst *)_self;

    self->asked_b = false;
    co_error_set(CO_NODE(self), CO_ERR_GUARDING, CO_ERR_REG_COMMUNICATION, NULL);
    CRF_EMIT(&inactive_st);
    (void)e_pst;
}
