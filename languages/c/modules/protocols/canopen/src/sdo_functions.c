#include <string.h>
#include "canopen.h"
#include "sdo_common.h"
#include "sdo_functions.h"

/*
 * SDO server. The functions that take a frame say with sdo_go what comes next; the machine (doc/sdo.html) goes there
 * right after them.
 */

static void sdo_go(sdo_tst* self, sdo_next_ten next_en)
{
    self->next_u8 = next_en;
    if (SDO_STAY != next_en) self->in_block_b = SDO_BLOCK_DL == next_en;
}

static bool reply(sdo_tst* self, uint8_t command_u8, uint32_t low_u32, uint32_t high_u32)
{
    uint8_t data_au8[8];

    co_put_u32(data_au8, (low_u32 << 8) | command_u8);
    co_put_u32(data_au8 + 4, high_u32);

    return co_send_frame(self, CO_COB_ID(self->par_st.cob_server_u32), data_au8, 8);
}

/* index and sub-index as they lie in bytes 1 to 3 */
static uint32_t multiplexer(uint32_t mlx_u32)
{
    return ((mlx_u32 >> 8) & 0xFFFF) | ((mlx_u32 & 0xFF) << 16);
}

static void abort_with(sdo_tst* self, uint32_t code_u32)
{
    reply(self, CO_SDO_ABORT, multiplexer(self->mlx_u32), code_u32);
    sdo_go(self, SDO_IDLE);
}

void sdo_abort_transfer(chsm_tst *_self, const cevent_tst *e_pst, uint32_t abort_code_u32)
{
    abort_with((sdo_tst *)_self, abort_code_u32);
    (void)e_pst;
}

static uint32_t call_hook(sdo_tst* self, od_op_ten op_en, uint8_t* data_pu8, uint32_t offset_u32, uint32_t* size_pu32)
{
    od_access_tst   access_st = {.data_pu8 = data_pu8, .offset_u32 = offset_u32, .size_u32 = *size_pu32};
    uint32_t        abort_u32 = od_hook(CO_NODE(self), self->active_obj_pst, &access_st, op_en);

    *size_pu32 = access_st.size_u32;
    return abort_u32;
}

static bool is(const sdo_tst* self, uint16_t attribute_u16)
{
    return 0 != (self->active_obj_pst->flags_u16 & attribute_u16);
}

/* Values of up to 8 bytes are collected and checked before they are stored. */
static bool is_short(const sdo_tst* self)
{
    return !is(self, OD_ATTR_DOMAIN) && (self->active_obj_pst->size_u32 <= 8);
}

static uint32_t begin_download(sdo_tst* self, uint32_t announced_u32)
{
    const od_entry_tst* entry_pst = self->active_obj_pst;

    if (!is(self, OD_ATTR_WRITE)) return CO_SDO_ABORT_READ_ONLY_OBJECT;
    if (!is(self, OD_ATTR_DOMAIN) && (announced_u32 > entry_pst->size_u32)) return CO_SDO_ABORT_LENGTH_TOO_HIGH;
    if (is_short(self) && !is(self, OD_ATTR_STRING) && announced_u32 && (announced_u32 < entry_pst->size_u32))
    {
        return CO_SDO_ABORT_LENGTH_TOO_LOW;
    }

    self->offset_u32 = 0;
    self->size_u32 = announced_u32;
    self->held_u8 = 0;
    self->crc_u16 = 0;

    return 0;
}

static uint32_t store(sdo_tst* self, uint8_t* data_pu8, uint32_t size_u32)
{
    const od_entry_tst* entry_pst = self->active_obj_pst;
    uint32_t            offset_u32 = self->offset_u32;
    uint32_t            abort_u32 = 0;

    if (is(self, OD_ATTR_DOMAIN))
    {
        if (size_u32) abort_u32 = call_hook(self, OD_OP_DOMAIN_WRITE, data_pu8, offset_u32, &size_u32);
    }
    else if (size_u32 > entry_pst->size_u32 - offset_u32)
    {
        return CO_SDO_ABORT_LENGTH_TOO_HIGH;
    }
    else if (is_short(self))
    {
        memcpy(self->held_au8 + offset_u32, data_pu8, size_u32);
    }
    else
    {
        memcpy((uint8_t *)entry_pst->addr_u + offset_u32, data_pu8, size_u32);
    }
    self->offset_u32 += size_u32;

    return abort_u32;
}

static uint32_t end_download(sdo_tst* self)
{
    const od_entry_tst* entry_pst = self->active_obj_pst;
    uint32_t            size_u32 = self->offset_u32;
    uint32_t            abort_u32;

    if (self->size_u32 && (self->size_u32 != size_u32))
    {
        return (size_u32 < self->size_u32) ? CO_SDO_ABORT_LENGTH_TOO_LOW : CO_SDO_ABORT_LENGTH_TOO_HIGH;
    }
    if (is(self, OD_ATTR_DOMAIN)) return call_hook(self, OD_OP_DOMAIN_END, NULL, 0, &size_u32);

    if (is_short(self))
    {
        if (!is(self, OD_ATTR_STRING) && (size_u32 != entry_pst->size_u32)) return CO_SDO_ABORT_LENGTH_MISMATCH;
        abort_u32 = call_hook(self, OD_OP_CHECK, self->held_au8, 0, &size_u32);
        if (abort_u32) return abort_u32;
        od_put(entry_pst, 0, self->held_au8, size_u32);
    }
    if (is(self, OD_ATTR_STRING) && (size_u32 < entry_pst->size_u32)) ((uint8_t *)entry_pst->addr_u)[size_u32] = 0;

    return call_hook(self, OD_OP_WRITTEN, NULL, 0, &size_u32);
}

static uint32_t begin_upload(sdo_tst* self)
{
    const od_entry_tst* entry_pst = self->active_obj_pst;
    uint32_t            abort_u32;

    if (!is(self, OD_ATTR_READ)) return CO_SDO_ABORT_WRITE_ONLY_OBJECT;

    self->offset_u32 = 0;
    self->crc_u16 = 0;
    self->size_u32 = entry_pst->size_u32;
    abort_u32 = call_hook(self, OD_OP_READ, NULL, 0, &self->size_u32);
    if (abort_u32) return abort_u32;

    if (is(self, OD_ATTR_STRING))
    {
        const uint8_t* end_pu8 = memchr((const void *)entry_pst->addr_u, 0, entry_pst->size_u32);

        self->size_u32 = end_pu8 ? (uint32_t)(end_pu8 - (const uint8_t *)entry_pst->addr_u) : entry_pst->size_u32;
    }
    else if (!is(self, OD_ATTR_DOMAIN))
    {
        self->size_u32 = entry_pst->size_u32;
    }
    /* a copy, so a number cannot change between two segments */
    if (is_short(self)) od_get(entry_pst, 0, self->held_au8, self->size_u32);

    return 0;
}

static uint32_t fetch(sdo_tst* self, uint8_t* data_pu8, uint32_t size_u32)
{
    if (is(self, OD_ATTR_DOMAIN))
    {
        return size_u32 ? call_hook(self, OD_OP_DOMAIN_READ, data_pu8, self->offset_u32, &size_u32) : 0;
    }

    memcpy(data_pu8, (is_short(self) ? self->held_au8 : (const uint8_t *)self->active_obj_pst->addr_u) + self->offset_u32, size_u32);
    return 0;
}

static uint8_t left(const sdo_tst* self)
{
    uint32_t left_u32 = self->size_u32 - self->offset_u32;

    return (left_u32 < 7) ? (uint8_t)left_u32 : 7;
}

static uint32_t expedited_download(sdo_tst* self, uint8_t* data_au8)
{
    uint8_t     command_u8 = data_au8[0];
    uint32_t    size_u32 = (command_u8 & 1) ? 4u - ((command_u8 >> 2) & 3) : self->active_obj_pst->size_u32;
    uint32_t    abort_u32 = begin_download(self, 0);

    if (abort_u32) return abort_u32;
    if ((size_u32 > 4) || ((size_u32 != self->active_obj_pst->size_u32) && !is(self, OD_ATTR_DOMAIN | OD_ATTR_STRING)))
    {
        return (size_u32 > self->active_obj_pst->size_u32) ? CO_SDO_ABORT_LENGTH_TOO_HIGH : CO_SDO_ABORT_LENGTH_TOO_LOW;
    }

    abort_u32 = store(self, data_au8 + 4, size_u32);
    return abort_u32 ? abort_u32 : end_download(self);
}

static void upload(sdo_tst* self)
{
    uint8_t data_au8[4] = {0};

    if (self->size_u32 && (self->size_u32 <= 4))
    {
        uint32_t abort_u32 = fetch(self, data_au8, self->size_u32);

        if (abort_u32)
        {
            abort_with(self, abort_u32);
            return;
        }
        reply(self, 0x43 | ((4 - self->size_u32) << 2), multiplexer(self->mlx_u32), co_u32(data_au8));
        sdo_go(self, SDO_IDLE);
        return;
    }

    self->toggle_u8 = 0;
    reply(self, CO_SDO_UL_RESP_SEG_INIT_SI, multiplexer(self->mlx_u32), self->size_u32);
    sdo_go(self, SDO_SEGMENTED_UL);
}

/* The first frame of a transfer; also ends the one that is running. */
static void request(sdo_tst* self, uint8_t* data_au8)
{
    uint8_t     command_u8 = data_au8[0];
    uint8_t     specifier_u8 = command_u8 >> 5;
    uint32_t    abort_u32;

    if (4 == specifier_u8)
    {
        sdo_go(self, SDO_IDLE);
        return;
    }

    self->mlx_u32 = OD_MLX(co_u16(data_au8 + 1), data_au8[3]);
    if ((0 == specifier_u8) || (3 == specifier_u8) || (7 == specifier_u8) ||
        ((5 == specifier_u8) && (command_u8 & 3)) || ((6 == specifier_u8) && (command_u8 & 1)))
    {
        abort_with(self, CO_SDO_ABORT_INVALID_COMMAND);
        return;
    }

    self->active_obj_pst = od_find(CO_NODE(self)->config_st.od_pst, self->mlx_u32, &abort_u32);

    if (!abort_u32)
    {
        switch (specifier_u8)
        {
            case 1:     /* initiate download */
                if (command_u8 & 2)
                {
                    abort_u32 = expedited_download(self, data_au8);
                    if (!abort_u32) sdo_go(self, SDO_IDLE);
                }
                else
                {
                    abort_u32 = begin_download(self, (command_u8 & 1) ? co_u32(data_au8 + 4) : 0);
                    self->toggle_u8 = 0;
                    if (!abort_u32) sdo_go(self, SDO_SEGMENTED_DL);
                }
                if (!abort_u32) reply(self, CO_SDO_DL_RESP_EXP, multiplexer(self->mlx_u32), 0);
                break;

            case 2:     /* initiate upload */
                abort_u32 = begin_upload(self);
                if (!abort_u32) upload(self);
                break;

            case 5:     /* initiate block upload */
                self->block_size_u8 = data_au8[4];
                if ((0 == self->block_size_u8) || (self->block_size_u8 > 127))
                {
                    abort_u32 = CO_SDO_ABORT_INVALID_BLOCK_SIZE;
                    break;
                }
                abort_u32 = begin_upload(self);
                if (abort_u32) break;
                if (data_au8[5] && (self->size_u32 <= data_au8[5]))
                {
                    upload(self);       /* so short that the client wants the other protocol */
                    break;
                }
                self->crc_b = 0 != (command_u8 & 4);
                reply(self, CO_SDO_UL_RESP_BLK_INIT(self->crc_b), multiplexer(self->mlx_u32), self->size_u32);
                sdo_go(self, SDO_BLOCK_UL_START);
                break;

            default:    /* initiate block download */
                abort_u32 = begin_download(self, (command_u8 & 2) ? co_u32(data_au8 + 4) : 0);
                if (abort_u32) break;
                self->crc_b = 0 != (command_u8 & 4);
                self->sequence_u8 = 0;
                self->last_b = false;
                reply(self, CO_SDO_DL_RESP_BLK_INIT(self->crc_b), multiplexer(self->mlx_u32), SDO_BLOCK_SIZE);
                sdo_go(self, SDO_BLOCK_DL);
                break;
        }
    }

    if (abort_u32) abort_with(self, abort_u32);
}

/* The data of a frame for this server; false when it is another one, or not allowed now. */
static bool take(sdo_tst* self, const cevent_tst *e_pst, uint8_t* data_au8)
{
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    if (!co_frame_is(f_pst, self->par_st.cob_client_u32) || (self->par_st.cob_server_u32 & CO_COB_INVALID) ||
        (8 != co_frame_dlc(f_pst)) || !co_is_talking(CO_NODE(self))) return false;

    co_frame_data(f_pst, data_au8);
    self->timer_u32 = 0;
    self->quiet_u16 = 0;
    return true;
}

void sdo_request(chsm_tst *_self, const cevent_tst *e_pst)
{
    uint8_t data_au8[8];

    if (take((sdo_tst *)_self, e_pst, data_au8)) request((sdo_tst *)_self, data_au8);
}

void sdo_dl_segment(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst*    self = (sdo_tst *)_self;
    uint8_t     data_au8[8];
    uint8_t     toggle_u8;
    uint32_t    abort_u32;

    if (!take(self, e_pst, data_au8)) return;
    if (!IS_CO_SDO_DL_SEG_REQ(data_au8[0]))
    {
        request(self, data_au8);
        return;
    }

    toggle_u8 = (data_au8[0] >> 4) & 1;
    if (toggle_u8 != self->toggle_u8) return;       /* the segment came twice; the answer was given */

    abort_u32 = store(self, data_au8 + 1, 7 - ((data_au8[0] >> 1) & 7));
    if (!abort_u32 && (data_au8[0] & 1)) abort_u32 = end_download(self);
    if (abort_u32)
    {
        abort_with(self, abort_u32);
        return;
    }

    reply(self, CO_SDO_DL_SEG_RESP(toggle_u8), 0, 0);
    self->toggle_u8 ^= 1;
    if (data_au8[0] & 1) sdo_go(self, SDO_IDLE);
}

void sdo_ul_segment(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst*    self = (sdo_tst *)_self;
    uint8_t     data_au8[8] = {0};
    uint8_t     size_u8;
    uint32_t    abort_u32;

    if (!take(self, e_pst, data_au8)) return;
    if (!IS_CO_SDO_UL_SEG_REQ(data_au8[0]))
    {
        request(self, data_au8);
        return;
    }

    if (((data_au8[0] >> 4) & 1) != self->toggle_u8)
    {
        /* Asked for the previous segment again: the answer was lost. */
        if (0 == self->offset_u32)
        {
            abort_with(self, CO_SDO_ABORT_TOGGLE_BIT_NOT_ALTERNATED);
            return;
        }
        self->offset_u32 -= 7;
        self->toggle_u8 ^= 1;
    }

    memset(data_au8, 0, sizeof data_au8);
    size_u8 = left(self);
    abort_u32 = fetch(self, data_au8 + 1, size_u8);
    if (abort_u32)
    {
        abort_with(self, abort_u32);
        return;
    }

    data_au8[0] = CO_SDO_UL_RESP_SEG(self->toggle_u8, size_u8, (self->offset_u32 + size_u8 >= self->size_u32));
    if (!co_send_frame(self, CO_COB_ID(self->par_st.cob_server_u32), data_au8, 8)) return;
    self->offset_u32 += size_u8;
    self->toggle_u8 ^= 1;
    if (data_au8[0] & 1) sdo_go(self, SDO_IDLE);
}

/* The last segment is held back: only the end of the transfer says how many of its bytes count. */
static uint32_t release(sdo_tst* self, uint8_t size_u8, uint8_t* segment_au8)
{
    if (0 == self->held_u8) return 0;

    self->held_u8 = 0;
    self->crc_u16 = co_crc(self->crc_u16, segment_au8, size_u8);

    return store(self, segment_au8, size_u8);
}

void sdo_dl_subblock(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst*    self = (sdo_tst *)_self;
    uint8_t     data_au8[8];
    uint8_t     sequence_u8;

    if (!take(self, e_pst, data_au8)) return;

    sequence_u8 = data_au8[0] & 0x7F;
    if (0 == sequence_u8)
    {
        request(self, data_au8);            /* 0x80 is an abort */
        return;
    }
    if (sequence_u8 > SDO_BLOCK_SIZE)
    {
        abort_with(self, CO_SDO_ABORT_INVALID_SEQUENCE_NUM);
        return;
    }

    if (sequence_u8 == self->sequence_u8 + 1)
    {
        uint32_t abort_u32 = 0;

        self->sequence_u8 = sequence_u8;
        self->last_b = 0 != (data_au8[0] & 0x80);
        if (self->last_b)
        {
            /* how many of its bytes count, the end of the transfer tells */
            memcpy(self->segment_au8, data_au8 + 1, 7);
            self->held_u8 = 7;
        }
        else
        {
            self->crc_u16 = co_crc(self->crc_u16, data_au8 + 1, 7);
            abort_u32 = store(self, data_au8 + 1, 7);
        }
        if (abort_u32)
        {
            abort_with(self, abort_u32);
            return;
        }
    }

    /* End of the block: what came in order counts, the client repeats the rest. */
    if ((SDO_BLOCK_SIZE == sequence_u8) || (data_au8[0] & 0x80))
    {
        reply(self, CO_SDO_DL_REQ_BLK_ACK, self->sequence_u8 | (SDO_BLOCK_SIZE << 8), 0);
        self->sequence_u8 = 0;
        if (self->last_b) sdo_go(self, SDO_BLOCK_DL_END);
    }
}

void sdo_dl_block_end(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst*    self = (sdo_tst *)_self;
    uint8_t     data_au8[8];
    uint32_t    abort_u32;

    if (!take(self, e_pst, data_au8)) return;
    if (!IS_CO_SDO_DL_BLK_FINISH(data_au8[0]))
    {
        request(self, data_au8);
        return;
    }

    abort_u32 = release(self, 7 - ((data_au8[0] >> 2) & 7), self->segment_au8);
    if (!abort_u32 && self->crc_b && (self->crc_u16 != co_u16(data_au8 + 1))) abort_u32 = CO_SDO_ABORT_CRC_ERROR;
    if (!abort_u32) abort_u32 = end_download(self);
    if (abort_u32)
    {
        abort_with(self, abort_u32);
        return;
    }

    reply(self, CO_SDO_DL_BLK_FINISH_RESP, 0, 0);
    sdo_go(self, SDO_IDLE);
}

void sdo_ul_block_start(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst*    self = (sdo_tst *)_self;
    uint8_t     data_au8[8];

    if (!take(self, e_pst, data_au8)) return;
    if (CO_SDO_UL_REQ_BLK_START != data_au8[0])
    {
        request(self, data_au8);
        return;
    }

    self->block_start_u32 = 0;
    self->sequence_u8 = 0;
    self->last_b = false;
    sdo_ul_burst(_self, e_pst);
    sdo_go(self, SDO_BLOCK_UL);
}

/* Sends as much of the block as there are free events for; the rest follows with the next ticks. */
void sdo_ul_burst(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst* self = (sdo_tst *)_self;

    if (SIG_SYS_TICK_1ms == e_pst->sig) self->timer_u32++;
    while (!self->last_b && (self->sequence_u8 < self->block_size_u8))
    {
        uint8_t     data_au8[8] = {0};
        uint8_t     size_u8 = left(self);
        uint32_t    abort_u32 = fetch(self, data_au8 + 1, size_u8);

        if (abort_u32)
        {
            abort_with(self, abort_u32);
            return;
        }

        data_au8[0] = self->sequence_u8 + 1;
        if (self->offset_u32 + size_u8 >= self->size_u32) data_au8[0] |= 0x80;
        if (!co_send_frame(self, CO_COB_ID(self->par_st.cob_server_u32), data_au8, 8)) return;

        self->last_b = 0 != (data_au8[0] & 0x80);
        self->sequence_u8++;
        self->offset_u32 += size_u8;
        self->timer_u32 = 0;
    }
    (void)e_pst;
}

void sdo_ul_block_ack(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst*    self = (sdo_tst *)_self;
    uint8_t     data_au8[8];
    uint32_t    confirmed_u32;

    if (!take(self, e_pst, data_au8)) return;
    if (CO_SDO_UL_RESP_BLK_ACK != data_au8[0])
    {
        request(self, data_au8);
        return;
    }
    if (data_au8[1] > self->sequence_u8)
    {
        abort_with(self, CO_SDO_ABORT_INVALID_SEQUENCE_NUM);
        return;
    }
    if ((0 == data_au8[2]) || (data_au8[2] > 127))
    {
        abort_with(self, CO_SDO_ABORT_INVALID_BLOCK_SIZE);
        return;
    }

    /* Go on after the last segment that arrived in order; the checksum covers what is confirmed. */
    confirmed_u32 = self->block_start_u32 + 7u * data_au8[1];
    if (confirmed_u32 > self->size_u32) confirmed_u32 = self->size_u32;
    self->last_b = self->last_b && (data_au8[1] == self->sequence_u8);
    self->offset_u32 = self->block_start_u32;
    self->block_size_u8 = data_au8[2];
    while (self->crc_b && (self->offset_u32 < confirmed_u32))
    {
        uint8_t     size_u8 = (confirmed_u32 - self->offset_u32 < 7) ? (uint8_t)(confirmed_u32 - self->offset_u32) : 7;
        uint8_t     piece_au8[7];

        if (fetch(self, piece_au8, size_u8)) break;
        self->crc_u16 = co_crc(self->crc_u16, piece_au8, size_u8);
        self->offset_u32 += size_u8;
        if (self->offset_u32 == confirmed_u32) break;
    }
    self->offset_u32 = confirmed_u32;
    self->block_start_u32 = confirmed_u32;
    self->sequence_u8 = 0;

    if (self->last_b)
    {
        uint8_t last_u8 = self->size_u32 ? (uint8_t)((self->size_u32 - 1) % 7 + 1) : 0;

        reply(self, CO_SDO_UL_BLK_FINISH(last_u8), self->crc_b ? self->crc_u16 : 0, 0);
        sdo_go(self, SDO_BLOCK_UL_END);
        return;
    }

    sdo_ul_burst(_self, e_pst);
}

void sdo_ul_block_end(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst*    self = (sdo_tst *)_self;
    uint8_t     data_au8[8];

    if (!take(self, e_pst, data_au8)) return;
    if (CO_SDO_UL_BLK_FINISH_RESP == data_au8[0])
    {
        sdo_go(self, SDO_IDLE);
        return;
    }
    request(self, data_au8);
}

void sdo_enter(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_go((sdo_tst *)_self, SDO_STAY);
    ((sdo_tst *)_self)->timer_u32 = 0;
    (void)e_pst;
}

void sdo_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst* self = (sdo_tst *)_self;

    self->timer_u32++;
    if (self->in_block_b && (++self->quiet_u16 >= SDO_BLOCK_PAUSE_MS))
    {
        /* confirm the segments that came in order: the client sends the rest again */
        reply(self, CO_SDO_DL_REQ_BLK_ACK, self->sequence_u8 | (SDO_BLOCK_SIZE << 8), 0);
        self->sequence_u8 = 0;
        self->quiet_u16 = 0;
    }
    (void)e_pst;
}

bool sdo_next(chsm_tst *_self, const cevent_tst *e_pst, uint8_t next_u8)
{
    (void)e_pst;
    return next_u8 == ((sdo_tst *)_self)->next_u8;
}

bool sdo_timeout(chsm_tst *_self, const cevent_tst *e_pst)
{
    const sdo_tst*  self = (sdo_tst *)_self;
    uint32_t        timeout_u32 = CO_NODE(self)->config_st.sdo_timeout_ms_u32;

    (void)e_pst;
    return timeout_u32 && (self->timer_u32 >= timeout_u32);
}

void sdo_reset(chsm_tst *_self, const cevent_tst *e_pst)
{
    sdo_tst*            self = (sdo_tst *)_self;
    uint8_t             id_u8 = CO_NODE(self)->node_id_u8;
    const sdo_par_tst   first_st = {CO_COB(CO_SDO_RX), CO_COB(CO_SDO_TX), 0};

    self->par_st = self->defaults_pst ? *self->defaults_pst : first_st;
    self->par_st.cob_client_u32 = co_cob(self->par_st.cob_client_u32, id_u8);
    self->par_st.cob_server_u32 = co_cob(self->par_st.cob_server_u32, id_u8);
    self->next_u8 = SDO_STAY;
    (void)e_pst;
}

void sdo_server_add(co_node_tst* node_pst, sdo_tst* self, const sdo_par_tst* defaults_pst)
{
    memset(self, 0, sizeof *self);
    self->defaults_pst = defaults_pst;
    co_service_add(node_pst, &self->super, sdo_top);
}

/* COB-IDs change only while they are invalid, and only 11 bit identifiers are possible. */
uint32_t sdo_par_hook(od_access_tst* access_pst)
{
    if ((OD_OP_CHECK == access_pst->op_en) && (4 == access_pst->size_u32))
    {
        uint32_t now_u32 = *(const uint32_t *)access_pst->entry_pst->addr_u;
        uint32_t new_u32 = co_u32(access_pst->data_pu8);

        if (new_u32 & CO_COB_EXTENDED) return CO_SDO_ABORT_INVALID_VALUE;
        if (!(now_u32 & CO_COB_INVALID) && !(new_u32 & CO_COB_INVALID) && (CO_COB_ID(now_u32) != CO_COB_ID(new_u32)))
        {
            return CO_SDO_ABORT_PARAMETER_INCOMPATIBLE;
        }
    }

    return 0;
}
