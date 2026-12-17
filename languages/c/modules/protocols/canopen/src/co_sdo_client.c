#include <string.h>
#include "co_sdo_client.h"
#include "sdo_common.h"
#include "co_sdo_client_functions.h"

void co_sdo_client_add(co_node_tst* node_pst, co_sdo_client_tst* self, const sdo_par_tst* defaults_pst, uint32_t timeout_ms_u32)
{
    memset(self, 0, sizeof *self);
    self->defaults_pst = defaults_pst;
    self->timeout_ms_u32 = timeout_ms_u32;
    co_service_add(node_pst, &self->super, co_sdo_client_top);
}

static bool ask(co_sdo_client_tst* self, uint8_t node_id_u8, uint32_t mlx_u32, uint8_t* data_pu8, uint32_t size_u32, uint8_t step_u8)
{
    const sdo_par_tst* par_pst = &self->par_st;

    if (self->busy_b || !co_is_talking(CO_NODE(self))) return false;

    self->send_id_u16 = CO_SDO_RX + node_id_u8;
    self->receive_id_u16 = CO_SDO_TX + node_id_u8;
    if ((node_id_u8 == par_pst->node_id_u8) && !((par_pst->cob_client_u32 | par_pst->cob_server_u32) & CO_COB_INVALID))
    {
        self->send_id_u16 = CO_COB_ID(par_pst->cob_client_u32);
        self->receive_id_u16 = CO_COB_ID(par_pst->cob_server_u32);
    }
    self->node_id_u8 = node_id_u8;
    self->mlx_u32 = mlx_u32;
    self->data_pu8 = data_pu8;
    self->capacity_u32 = size_u32;
    self->wanted_u8 = step_u8;
    self->busy_b = true;

    return true;
}

bool co_sdo_write(co_sdo_client_tst* self, uint8_t node_id_u8, uint32_t mlx_u32, const void* data_pv, uint32_t size_u32, bool block_b)
{
    return ask(self, node_id_u8, mlx_u32, (uint8_t *)(uintptr_t)data_pv, size_u32, (block_b && (size_u32 > 4)) ? CO_SDO_DL_BLOCK : CO_SDO_DL);
}

bool co_sdo_read(co_sdo_client_tst* self, uint8_t node_id_u8, uint32_t mlx_u32, void* data_pv, uint32_t capacity_u32, bool block_b)
{
    return ask(self, node_id_u8, mlx_u32, data_pv, capacity_u32, block_b ? CO_SDO_UL_BLOCK : CO_SDO_UL);
}

static void go(co_sdo_client_tst* self, uint8_t step_u8)
{
    self->next_u8 = step_u8;
    if (CO_SDO_STAY != step_u8) self->in_block_b = CO_SDO_UL_BLOCK_RECEIVE == step_u8;
}

static bool send(co_sdo_client_tst* self, uint8_t command_u8, uint32_t low_u32, uint32_t high_u32)
{
    uint8_t data_au8[8];

    co_put_u32(data_au8, (low_u32 << 8) | command_u8);
    co_put_u32(data_au8 + 4, high_u32);

    return co_send_frame(self, self->send_id_u16, data_au8, 8);
}

static uint32_t multiplexer(const co_sdo_client_tst* self)
{
    return ((self->mlx_u32 >> 8) & 0xFFFF) | ((self->mlx_u32 & 0xFF) << 16);
}

static void finish(co_sdo_client_tst* self, uint32_t abort_u32)
{
    self->abort_u32 = abort_u32;
    go(self, CO_SDO_IDLE);
}

static void give_up(co_sdo_client_tst* self, uint32_t abort_u32)
{
    send(self, CO_SDO_ABORT, multiplexer(self), abort_u32);
    finish(self, abort_u32);
}

void client_cancel(chsm_tst *_self, const cevent_tst *e_pst, uint32_t abort_u32)
{
    give_up((co_sdo_client_tst *)_self, abort_u32);
    (void)e_pst;
}

static uint8_t part(uint32_t left_u32)
{
    return (left_u32 < 7) ? (uint8_t)left_u32 : 7;
}

/* Bytes that arrived: false when there are more than fit. */
static bool take_data(co_sdo_client_tst* self, const uint8_t* data_pu8, uint32_t size_u32)
{
    if (size_u32 > self->capacity_u32 - self->offset_u32)
    {
        give_up(self, CO_SDO_ABORT_OUT_OF_MEMORY);
        return false;
    }
    memcpy(self->data_pu8 + self->offset_u32, data_pu8, size_u32);
    self->offset_u32 += size_u32;
    return true;
}

/* The request each step begins with; tried again by the tick when there was no free event. */
static bool send_request(co_sdo_client_tst* self, uint8_t step_u8)
{
    uint8_t     data_au8[8] = {0};
    uint8_t     size_u8;

    switch (step_u8)
    {
        case CO_SDO_DL:
            if (self->capacity_u32 && (self->capacity_u32 <= 4))
            {
                memcpy(data_au8, self->data_pu8, self->capacity_u32);
                return send(self, 0x23 | ((4 - self->capacity_u32) << 2), multiplexer(self), co_u32(data_au8));
            }
            return send(self, CO_SDO_DL_REQ_SEG_INIT_SI, multiplexer(self), self->capacity_u32);

        case CO_SDO_DL_SEGMENT:
            size_u8 = part(self->capacity_u32 - self->offset_u32);
            data_au8[0] = CO_SDO_DL_SEG_REQ(self->toggle_u8, size_u8, (self->offset_u32 + size_u8 >= self->capacity_u32));
            memcpy(data_au8 + 1, self->data_pu8 + self->offset_u32, size_u8);
            return co_send_frame(self, self->send_id_u16, data_au8, 8);

        case CO_SDO_DL_BLOCK:
            return send(self, CO_SDO_DL_REQ_BLK_INIT(1, 1), multiplexer(self), self->capacity_u32);

        case CO_SDO_DL_BLOCK_END:
            size_u8 = self->capacity_u32 ? (uint8_t)((self->capacity_u32 - 1) % 7 + 1) : 0;
            return send(self, CO_SDO_DL_BLK_FINISH(size_u8), self->crc_b ? co_crc(0, self->data_pu8, self->capacity_u32) : 0, 0);

        case CO_SDO_UL:
            return send(self, CO_SDO_UL_REQ, multiplexer(self), 0);

        case CO_SDO_UL_SEGMENT:
            return send(self, CO_SDO_UL_REQ_SEG(self->toggle_u8), 0, 0);

        case CO_SDO_UL_BLOCK:
            return send(self, CO_SDO_UL_REQ_BLK_INIT(1), multiplexer(self), CO_SDO_CLIENT_BLOCK_SIZE);

        case CO_SDO_UL_BLOCK_RECEIVE:
            return send(self, CO_SDO_UL_REQ_BLK_START, 0, 0);

        default:
            return true;
    }
}

static void request(co_sdo_client_tst* self, uint8_t step_u8)
{
    self->wanted_u8 = step_u8;
    self->timer_u32 = 0;
    self->sent_b = send_request(self, step_u8);
}

/* Entry of every step of a transfer */
void client_begin(chsm_tst *_self, const cevent_tst *e_pst, uint8_t step_u8)
{
    co_sdo_client_tst* self = (co_sdo_client_tst *)_self;

    go(self, CO_SDO_STAY);
    if ((CO_SDO_DL == step_u8) || (CO_SDO_DL_BLOCK == step_u8) || (CO_SDO_UL == step_u8) || (CO_SDO_UL_BLOCK == step_u8))
    {
        self->offset_u32 = 0;
        self->toggle_u8 = 0;
        self->announced_u32 = 0;
        self->abort_u32 = 0;
        self->last_b = false;
    }
    if ((CO_SDO_DL_BLOCK_SEND == step_u8) || (CO_SDO_UL_BLOCK_RECEIVE == step_u8))
    {
        self->block_start_u32 = 0;
        self->sequence_u8 = 0;
    }
    request(self, step_u8);
    if (CO_SDO_DL_BLOCK_SEND == step_u8) client_burst(_self, e_pst);
}

/* Entry of the idle state: the last transfer is over, or there was none. */
void client_rest(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst* self = (co_sdo_client_tst *)_self;

    (void)e_pst;
    go(self, CO_SDO_STAY);
    if (!self->busy_b) return;

    self->busy_b = false;
    self->size_u32 = self->abort_u32 ? 0 : self->offset_u32;
    self->event_st = (co_sdo_client_event_tst){.super.sig = SIG_CANOPEN_SDO_DONE, .client_pst = self, .node_id_u8 = self->node_id_u8,
                                               .mlx_u32 = self->mlx_u32, .size_u32 = self->size_u32, .abort_u32 = self->abort_u32};
    CRF_EMIT(&self->event_st);
}

bool client_asked(chsm_tst *_self, const cevent_tst *e_pst, uint8_t step_u8)
{
    const co_sdo_client_tst* self = (co_sdo_client_tst *)_self;

    (void)e_pst;
    return self->busy_b && (step_u8 == self->wanted_u8);
}

bool client_next(chsm_tst *_self, const cevent_tst *e_pst, uint8_t next_u8)
{
    (void)e_pst;
    return next_u8 == ((co_sdo_client_tst *)_self)->next_u8;
}

bool client_timeout(chsm_tst *_self, const cevent_tst *e_pst)
{
    const co_sdo_client_tst* self = (co_sdo_client_tst *)_self;

    (void)e_pst;
    return self->timer_u32 >= self->timeout_ms_u32;
}

bool client_may_not_talk(chsm_tst *self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return !co_is_talking(CO_NODE(self));
}

void client_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst* self = (co_sdo_client_tst *)_self;

    self->timer_u32++;
    if (!self->sent_b) self->sent_b = send_request(self, self->wanted_u8);
    if (self->in_block_b && (++self->quiet_u16 >= SDO_BLOCK_PAUSE_MS))
    {
        send(self, CO_SDO_UL_RESP_BLK_ACK, self->sequence_u8 | (CO_SDO_CLIENT_BLOCK_SIZE << 8), 0);
        self->sequence_u8 = 0;
        self->quiet_u16 = 0;
    }
    (void)e_pst;
}

static bool answer(co_sdo_client_tst* self, const cevent_tst *e_pst, uint8_t* data_au8, bool segment_b)
{
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!co_frame_is(f_pst, self->receive_id_u16) || (8 != co_frame_dlc(f_pst))) return false;

    co_frame_data(f_pst, data_au8);
    self->quiet_u16 = 0;
    if ((CO_SDO_ABORT == data_au8[0]) || (!segment_b && (4 == data_au8[0] >> 5)))
    {
        uint32_t abort_u32 = co_u32(data_au8 + 4);

        /* a server without block transfer does not know the command */
        if ((CO_SDO_ABORT_INVALID_COMMAND == abort_u32) && (CO_SDO_DL_BLOCK == self->wanted_u8)) go(self, CO_SDO_DL);
        else if ((CO_SDO_ABORT_INVALID_COMMAND == abort_u32) && (CO_SDO_UL_BLOCK == self->wanted_u8)) go(self, CO_SDO_UL);
        else finish(self, abort_u32 ? abort_u32 : CO_SDO_ABORT_GENERAL_ERROR);
        return false;
    }
    self->timer_u32 = 0;

    return true;
}

static bool right_object(co_sdo_client_tst* self, const uint8_t* data_au8)
{
    if (OD_MLX(co_u16(data_au8 + 1), data_au8[3]) == self->mlx_u32) return true;
    give_up(self, CO_SDO_ABORT_PARAMETER_INCOMPATIBLE);
    return false;
}

void client_dl_begun(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst*  self = (co_sdo_client_tst *)_self;
    uint8_t             data_au8[8];

    if (!answer(self, e_pst, data_au8, false)) return;
    if (3 != data_au8[0] >> 5) give_up(self, CO_SDO_ABORT_INVALID_COMMAND);
    else if (!right_object(self, data_au8)) return;
    else if (self->capacity_u32 && (self->capacity_u32 <= 4))
    {
        self->offset_u32 = self->capacity_u32;
        finish(self, 0);
    }
    else go(self, CO_SDO_DL_SEGMENT);
}

void client_dl_segment(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst*  self = (co_sdo_client_tst *)_self;
    uint8_t             data_au8[8];

    if (!answer(self, e_pst, data_au8, false)) return;
    if (1 != data_au8[0] >> 5)
    {
        give_up(self, CO_SDO_ABORT_INVALID_COMMAND);
        return;
    }
    if (((data_au8[0] >> 4) & 1) != self->toggle_u8)
    {
        give_up(self, CO_SDO_ABORT_TOGGLE_BIT_NOT_ALTERNATED);
        return;
    }

    self->offset_u32 += part(self->capacity_u32 - self->offset_u32);
    self->toggle_u8 ^= 1;
    if (self->offset_u32 >= self->capacity_u32) finish(self, 0);
    else request(self, CO_SDO_DL_SEGMENT);
}

void client_dl_block_begun(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst*  self = (co_sdo_client_tst *)_self;
    uint8_t             data_au8[8];

    if (!answer(self, e_pst, data_au8, false)) return;
    if (0xA0 != (data_au8[0] & 0xE3)) give_up(self, CO_SDO_ABORT_INVALID_COMMAND);
    else if (!right_object(self, data_au8)) return;
    else if ((0 == data_au8[4]) || (data_au8[4] > 127)) give_up(self, CO_SDO_ABORT_INVALID_BLOCK_SIZE);
    else
    {
        self->crc_b = 0 != (data_au8[0] & 4);
        self->block_size_u8 = data_au8[4];
        go(self, CO_SDO_DL_BLOCK_SEND);
    }
}

void client_burst(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst* self = (co_sdo_client_tst *)_self;

    while (!self->last_b && (self->sequence_u8 < self->block_size_u8))
    {
        uint8_t data_au8[8] = {0};
        uint8_t size_u8 = part(self->capacity_u32 - self->offset_u32);
        bool    last_b = self->offset_u32 + size_u8 >= self->capacity_u32;

        data_au8[0] = (uint8_t)((self->sequence_u8 + 1) | (last_b ? 0x80 : 0));
        memcpy(data_au8 + 1, self->data_pu8 + self->offset_u32, size_u8);
        if (!co_send_frame(self, self->send_id_u16, data_au8, 8)) return;

        self->sequence_u8++;
        self->offset_u32 += size_u8;
        self->last_b = last_b;
        self->timer_u32 = 0;
    }
    (void)e_pst;
}

void client_dl_block_ack(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst*  self = (co_sdo_client_tst *)_self;
    uint8_t             data_au8[8];

    if (!answer(self, e_pst, data_au8, false)) return;
    if (0xA2 != (data_au8[0] & 0xE3)) give_up(self, CO_SDO_ABORT_INVALID_COMMAND);
    else if (data_au8[1] > self->sequence_u8) give_up(self, CO_SDO_ABORT_INVALID_SEQUENCE_NUM);
    else if ((0 == data_au8[2]) || (data_au8[2] > 127)) give_up(self, CO_SDO_ABORT_INVALID_BLOCK_SIZE);
    else if (self->last_b && (data_au8[1] == self->sequence_u8)) go(self, CO_SDO_DL_BLOCK_END);
    else
    {
        self->block_start_u32 += 7u * data_au8[1];
        self->offset_u32 = self->block_start_u32;
        self->sequence_u8 = 0;
        self->last_b = false;
        self->block_size_u8 = data_au8[2];
        client_burst(_self, e_pst);
    }
}

void client_dl_block_ended(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst*  self = (co_sdo_client_tst *)_self;
    uint8_t             data_au8[8];

    if (!answer(self, e_pst, data_au8, false)) return;
    if (0xA1 != (data_au8[0] & 0xE3)) give_up(self, CO_SDO_ABORT_INVALID_COMMAND);
    else finish(self, 0);
}

static void upload_begun(co_sdo_client_tst* self, uint8_t* data_au8)
{
    if (2 != data_au8[0] >> 5) give_up(self, CO_SDO_ABORT_INVALID_COMMAND);
    else if (!right_object(self, data_au8)) return;
    else if (data_au8[0] & 2)
    {
        uint32_t size_u32 = (data_au8[0] & 1) ? 4 - ((data_au8[0] >> 2) & 3) : 4;

        if ((0 == (data_au8[0] & 1)) && (size_u32 > self->capacity_u32)) size_u32 = self->capacity_u32;
        if (take_data(self, data_au8 + 4, size_u32)) finish(self, 0);
    }
    else
    {
        self->announced_u32 = (data_au8[0] & 1) ? co_u32(data_au8 + 4) : 0;
        if (self->announced_u32 > self->capacity_u32) give_up(self, CO_SDO_ABORT_OUT_OF_MEMORY);
        else go(self, CO_SDO_UL_SEGMENT);
    }
}

void client_ul_begun(chsm_tst *_self, const cevent_tst *e_pst)
{
    uint8_t data_au8[8];

    if (answer((co_sdo_client_tst *)_self, e_pst, data_au8, false)) upload_begun((co_sdo_client_tst *)_self, data_au8);
}

static void check_length(co_sdo_client_tst* self)
{
    if (self->announced_u32 && (self->announced_u32 != self->offset_u32)) give_up(self, CO_SDO_ABORT_LENGTH_MISMATCH);
    else finish(self, 0);
}

void client_ul_segment(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst*  self = (co_sdo_client_tst *)_self;
    uint8_t             data_au8[8];

    if (!answer(self, e_pst, data_au8, false)) return;
    if (0 != data_au8[0] >> 5)
    {
        give_up(self, CO_SDO_ABORT_INVALID_COMMAND);
        return;
    }
    if (((data_au8[0] >> 4) & 1) != self->toggle_u8)
    {
        give_up(self, CO_SDO_ABORT_TOGGLE_BIT_NOT_ALTERNATED);
        return;
    }
    if (!take_data(self, data_au8 + 1, 7 - ((data_au8[0] >> 1) & 7))) return;

    self->toggle_u8 ^= 1;
    if (data_au8[0] & 1) check_length(self);
    else request(self, CO_SDO_UL_SEGMENT);
}

void client_ul_block_begun(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst*  self = (co_sdo_client_tst *)_self;
    uint8_t             data_au8[8];

    if (!answer(self, e_pst, data_au8, false)) return;
    if (2 == data_au8[0] >> 5)
    {
        upload_begun(self, data_au8);           /* the server chose the other protocol */
        return;
    }
    if (0xC0 != (data_au8[0] & 0xE1)) give_up(self, CO_SDO_ABORT_INVALID_COMMAND);
    else if (!right_object(self, data_au8)) return;
    else
    {
        self->crc_b = 0 != (data_au8[0] & 4);
        self->announced_u32 = (data_au8[0] & 2) ? co_u32(data_au8 + 4) : 0;
        if (self->announced_u32 > self->capacity_u32) give_up(self, CO_SDO_ABORT_OUT_OF_MEMORY);
        else go(self, CO_SDO_UL_BLOCK_RECEIVE);
    }
}

void client_ul_block_segment(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst*  self = (co_sdo_client_tst *)_self;
    uint8_t             data_au8[8];
    uint8_t             sequence_u8;

    if (!answer(self, e_pst, data_au8, true)) return;

    sequence_u8 = data_au8[0] & 0x7F;
    if (sequence_u8 == self->sequence_u8 + 1)
    {
        uint32_t room_u32 = self->capacity_u32 - self->offset_u32;

        /* The last segment may have more bytes than the object: the end of the transfer tells. */
        self->last_b = 0 != (data_au8[0] & 0x80);
        self->unused_u8 = (self->last_b && (room_u32 < 7)) ? (uint8_t)(7 - room_u32) : 0;
        if (!take_data(self, data_au8 + 1, 7u - self->unused_u8)) return;
        self->sequence_u8 = sequence_u8;
    }
    if ((CO_SDO_CLIENT_BLOCK_SIZE == sequence_u8) || (data_au8[0] & 0x80))
    {
        send(self, CO_SDO_UL_RESP_BLK_ACK, self->sequence_u8 | (CO_SDO_CLIENT_BLOCK_SIZE << 8), 0);
        self->sequence_u8 = 0;
        if (self->last_b) go(self, CO_SDO_UL_BLOCK_END);
    }
}

void client_ul_block_ended(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst*  self = (co_sdo_client_tst *)_self;
    uint8_t             data_au8[8];
    uint8_t             unused_u8;

    if (!answer(self, e_pst, data_au8, false)) return;
    unused_u8 = (data_au8[0] >> 2) & 7;
    if (0xC1 != (data_au8[0] & 0xE3))
    {
        give_up(self, CO_SDO_ABORT_INVALID_COMMAND);
        return;
    }
    if (unused_u8 < self->unused_u8)
    {
        give_up(self, CO_SDO_ABORT_OUT_OF_MEMORY);
        return;
    }

    self->offset_u32 -= unused_u8 - self->unused_u8;
    if (self->crc_b && (co_crc(0, self->data_pu8, self->offset_u32) != co_u16(data_au8 + 1)))
    {
        give_up(self, CO_SDO_ABORT_CRC_ERROR);
        return;
    }
    send(self, CO_SDO_UL_BLK_FINISH_RESP, 0, 0);
    check_length(self);
}

void client_reset(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_sdo_client_tst* self = (co_sdo_client_tst *)_self;

    self->par_st = self->defaults_pst ? *self->defaults_pst : (sdo_par_tst){CO_COB_INVALID, CO_COB_INVALID, 0};
    self->par_st.cob_client_u32 = co_cob(self->par_st.cob_client_u32, CO_NODE(self)->node_id_u8);
    self->par_st.cob_server_u32 = co_cob(self->par_st.cob_server_u32, CO_NODE(self)->node_id_u8);
    (void)e_pst;
}
