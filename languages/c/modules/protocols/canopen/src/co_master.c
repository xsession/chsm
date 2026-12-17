#include <string.h>
#include "co_master.h"
#include "co_remote_functions.h"

void co_remote_add(co_node_tst* node_pst, co_remote_tst* self, const co_remote_cfg_tst* config_pst, co_sdo_client_tst* client_pst)
{
    memset(self, 0, sizeof *self);
    self->config_pst = config_pst;
    self->client_pst = client_pst;
    self->nmt_state_u8 = CO_NMT_STATE_UNKNOWN;
    co_service_add(node_pst, &self->super, co_remote_top);
}

void co_remote_start(co_remote_tst* self)
{
    self->started_b = co_nmt_send(CO_NODE(self), CO_NMT_CMD_START, self->config_pst->node_id_u8);
}

void remote_tell(chsm_tst *_self, const cevent_tst *e_pst, uint8_t state_u8)
{
    co_remote_tst* self = (co_remote_tst *)_self;

    self->state_en = (co_remote_state_ten)state_u8;
    self->event_st.super.sig = SIG_CANOPEN_REMOTE;
    self->event_st.remote_pst = self;
    self->event_st.node_id_u8 = self->config_pst->node_id_u8;
    self->event_st.state_en = self->state_en;
    CRF_EMIT(&self->event_st);
    (void)e_pst;
}

void remote_rest(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_remote_tst* self = (co_remote_tst *)_self;

    self->timer_u32 = 0;
    self->bootup_b = false;
    self->nmt_state_u8 = CO_NMT_STATE_UNKNOWN;
    (void)e_pst;
}

static void give_back(co_remote_tst* self)
{
    if (self->client_pst->owner_pv == self) self->client_pst->owner_pv = NULL;
    self->waiting_b = false;
}

static void begin(co_remote_tst* self)
{
    self->step_u8 = 0;
    self->waiting_b = false;
    self->ended_b = false;
    self->failed_b = false;
    self->silent_b = false;
    self->bootup_b = false;
    self->event_st.mlx_u32 = 0;
    self->event_st.value_u32 = 0;
}

void remote_begin_identity(chsm_tst *self, const cevent_tst *e_pst)
{
    begin((co_remote_tst *)self);
    (void)e_pst;
}

void remote_begin_configuration(chsm_tst *self, const cevent_tst *e_pst)
{
    begin((co_remote_tst *)self);
    (void)e_pst;
}

/* True when the client is ours and has finished; starts nothing. */
static bool client_is_free(co_remote_tst* self)
{
    if (co_sdo_client_busy(self->client_pst)) return false;
    if (self->client_pst->owner_pv && (self->client_pst->owner_pv != self)) return false;
    self->client_pst->owner_pv = self;
    return true;
}

static void fail(co_remote_tst* self, uint32_t mlx_u32, uint32_t value_u32)
{
    self->failed_b = true;
    self->event_st.mlx_u32 = mlx_u32;
    self->event_st.value_u32 = value_u32;
    give_back(self);
}

/* Reads 0x1000 and 0x1018:1 to 4; the first answer also says that the node is there. */
void remote_identify(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_remote_tst*              self = (co_remote_tst *)_self;
    const co_remote_cfg_tst*    config_pst = self->config_pst;

    (void)e_pst;
    if (self->ended_b || self->failed_b || self->silent_b) return;

    for (;;)
    {
        uint32_t    mlx_u32 = self->step_u8 ? OD_MLX(0x1018, self->step_u8) : OD_MLX(0x1000, 0);
        uint32_t    expected_u32 = (0 == self->step_u8) ? config_pst->device_type_u32 :
                                   (self->step_u8 <= 4) ? config_pst->identity_au32[self->step_u8 - 1] : 0;

        if (self->waiting_b)
        {
            uint8_t data_au8[4];

            if (co_sdo_client_busy(self->client_pst)) return;
            self->waiting_b = false;
            if (CO_SDO_ABORT_TIMEOUT == self->client_pst->abort_u32)
            {
                self->silent_b = true;
                give_back(self);
                return;
            }
            memcpy(data_au8, &self->value_u32, 4);
            if (expected_u32 && (self->client_pst->abort_u32 || (co_u32(data_au8) != expected_u32)))
            {
                fail(self, mlx_u32, self->client_pst->abort_u32 ? self->client_pst->abort_u32 : co_u32(data_au8));
                return;
            }
            self->step_u8++;
            continue;
        }
        if (self->step_u8 > 4)
        {
            give_back(self);
            self->ended_b = true;
            return;
        }
        if (self->step_u8 && (0 == expected_u32))
        {
            self->step_u8++;
            continue;
        }
        if (!client_is_free(self)) return;
        self->value_u32 = 0;
        self->waiting_b = co_sdo_read(self->client_pst, config_pst->node_id_u8, mlx_u32, &self->value_u32, 4, false);
        return;
    }
}

void remote_configure(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_remote_tst*              self = (co_remote_tst *)_self;
    const co_remote_cfg_tst*    config_pst = self->config_pst;
    co_remote_write_tst         write_st;

    (void)e_pst;
    if (self->ended_b || self->failed_b || self->silent_b) return;

    if (self->waiting_b)
    {
        if (co_sdo_client_busy(self->client_pst)) return;
        self->waiting_b = false;
        if (CO_SDO_ABORT_TIMEOUT == self->client_pst->abort_u32)
        {
            self->silent_b = true;
            give_back(self);
            return;
        }
        if (self->client_pst->abort_u32)
        {
            fail(self, self->client_pst->mlx_u32, self->client_pst->abort_u32);
            return;
        }
        self->step_u8++;
    }

    if (self->step_u8 < config_pst->write_count_u8)
    {
        write_st = config_pst->writes_ast[self->step_u8];
    }
    else if ((self->step_u8 == config_pst->write_count_u8) && config_pst->heartbeat_ms_u16)
    {
        write_st = (co_remote_write_tst){OD_MLX(0x1017, 0), config_pst->heartbeat_ms_u16, 2};
    }
    else
    {
        give_back(self);
        self->ended_b = true;
        return;
    }

    if (!client_is_free(self)) return;
    co_put_u32((uint8_t *)&self->value_u32, write_st.value_u32);
    self->waiting_b = co_sdo_write(self->client_pst, config_pst->node_id_u8, write_st.mlx_u32, &self->value_u32, write_st.size_u8, false);
}

void remote_run(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_remote_tst* self = (co_remote_tst *)_self;

    self->timer_u32 = 0;
    self->guard_timer_u32 = 0;
    self->missed_u8 = 0;
    self->toggle_b = false;
    self->bootup_b = false;
    self->started_b = self->config_pst->wait_for_start_b;
    if (!self->started_b) co_remote_start(self);
    (void)e_pst;
}

void remote_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_remote_tst*  self = (co_remote_tst *)_self;
    uint8_t         data_au8[8];
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!co_frame_is(f_pst, CO_NMT + self->config_pst->node_id_u8) || (1 != co_frame_dlc(f_pst))) return;

    co_frame_data(f_pst, data_au8);
    if (CO_NMT_STATE_BOOTUP == data_au8[0])
    {
        self->bootup_b = true;
        return;
    }
    /* An answer to guarding has a toggle bit; one that does not alternate does not count. */
    if (!self->config_pst->heartbeat_ms_u16 && self->config_pst->guard_ms_u16)
    {
        if ((0 != (data_au8[0] & 0x80)) != self->toggle_b) return;
        self->toggle_b = !self->toggle_b;
        self->missed_u8 = 0;
    }
    self->nmt_state_u8 = data_au8[0] & 0x7F;
    self->timer_u32 = 0;
}

void remote_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    ((co_remote_tst *)_self)->timer_u32++;
    (void)e_pst;
}

void remote_watch(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_remote_tst*              self = (co_remote_tst *)_self;
    const co_remote_cfg_tst*    config_pst = self->config_pst;

    remote_tick(_self, e_pst);
    if (!self->started_b) co_remote_start(self);

    if (!config_pst->heartbeat_ms_u16 && config_pst->guard_ms_u16 && (++self->guard_timer_u32 >= config_pst->guard_ms_u16) &&
        co_send_remote_request(self, CO_NMT + config_pst->node_id_u8, 1))
    {
        self->guard_timer_u32 = 0;
        self->missed_u8++;
    }
}

bool remote_retry_due(chsm_tst *_self, const cevent_tst *e_pst)
{
    const co_remote_tst* self = (co_remote_tst *)_self;

    (void)e_pst;
    return co_is_talking(CO_NODE(self)) && (self->bootup_b || (self->timer_u32 >= self->config_pst->retry_ms_u16));
}

bool remote_done(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_remote_tst *)_self)->ended_b;
}

bool remote_failed(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_remote_tst *)_self)->failed_b;
}

bool remote_no_answer(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_remote_tst *)_self)->silent_b;
}

bool remote_restarted(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return ((co_remote_tst *)_self)->bootup_b;
}

bool remote_silent(chsm_tst *_self, const cevent_tst *e_pst)
{
    const co_remote_tst*        self = (co_remote_tst *)_self;
    const co_remote_cfg_tst*    config_pst = self->config_pst;

    (void)e_pst;
    if (config_pst->heartbeat_ms_u16) return self->timer_u32 >= 3u * config_pst->heartbeat_ms_u16;
    return config_pst->guard_ms_u16 && (self->missed_u8 > (config_pst->life_factor_u8 ? config_pst->life_factor_u8 : 1));
}

void remote_report_lost(chsm_tst *_self, const cevent_tst *e_pst)
{
    const co_remote_tst*    self = (co_remote_tst *)_self;
    uint8_t                 info_au8[5] = {self->config_pst->node_id_u8};

    co_error_set(CO_NODE(_self), CO_ERR_GUARDING, CO_ERR_REG_COMMUNICATION, info_au8);
    remote_tell(_self, e_pst, CO_REMOTE_LOST);
}

void remote_report_running(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_error_clear(CO_NODE(_self), CO_ERR_GUARDING, ((co_remote_tst *)_self)->config_pst->node_id_u8);
    remote_tell(_self, e_pst, CO_REMOTE_RUNNING);
}
