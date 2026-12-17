#ifndef CO_SDO_CLIENT_H
#define CO_SDO_CLIENT_H

#include "canopen.h"

/*
 * Reads and writes the dictionary of other nodes (doc/sdo_client.html), one transfer at a time. Data of up to 4 bytes
 * go in one frame, more in segments, or in blocks when asked for; a server without block transfer gets segments.
 *
 *      if (co_sdo_read(&client_st, 5, OD_MLX(0x1018, 1), buffer_au8, sizeof buffer_au8, false)) ...
 *      ... SIG_CANOPEN_SDO_DONE, or: co_sdo_client_busy() is false, result in abort_u32 (0: fine) and size_u32
 *
 * The buffer belongs to the client until then. Numbers in it are little endian.
 */

#ifndef CO_SDO_CLIENT_BLOCK_SIZE
#define CO_SDO_CLIENT_BLOCK_SIZE 16
#endif

typedef struct co_sdo_client_tst co_sdo_client_tst;

typedef struct co_sdo_client_event_tst
{
    cevent_tst              super;
    co_sdo_client_tst*      client_pst;
    uint8_t                 node_id_u8;
    uint32_t                mlx_u32;
    uint32_t                size_u32;
    uint32_t                abort_u32;              // 0: done
} co_sdo_client_event_tst;

#define SIG_CANOPEN_SDO_DONE_TYPE co_sdo_client_event_tst

typedef enum co_sdo_step_ten
{
    CO_SDO_STAY,
    CO_SDO_IDLE,
    CO_SDO_DL,
    CO_SDO_DL_SEGMENT,
    CO_SDO_DL_BLOCK,
    CO_SDO_DL_BLOCK_SEND,
    CO_SDO_DL_BLOCK_END,
    CO_SDO_UL,
    CO_SDO_UL_SEGMENT,
    CO_SDO_UL_BLOCK,
    CO_SDO_UL_BLOCK_RECEIVE,
    CO_SDO_UL_BLOCK_END,
} co_sdo_step_ten;

struct co_sdo_client_tst
{
    /* PUBLIC */
    co_service_tst          super;
    sdo_par_tst             par_st;                 // 0x1280; used when its node id is the one asked for
    uint32_t                timeout_ms_u32;
    uint32_t                size_u32;               // bytes read
    uint32_t                abort_u32;
    const void*             owner_pv;               // for programs where several parts share the client

    /* PRIVATE */
    const sdo_par_tst*      defaults_pst;
    uint8_t*                data_pu8;
    uint32_t                capacity_u32;           // of the buffer, or the length to write
    uint32_t                mlx_u32;
    uint32_t                offset_u32;
    uint32_t                block_start_u32;
    uint32_t                announced_u32;
    uint32_t                timer_u32;
    uint16_t                send_id_u16;
    uint16_t                receive_id_u16;
    uint16_t                crc_u16;
    uint8_t                 node_id_u8;
    uint8_t                 next_u8;
    uint8_t                 wanted_u8;              // the step that begins the transfer
    uint8_t                 toggle_u8;
    uint8_t                 sequence_u8;
    uint8_t                 block_size_u8;
    uint8_t                 unused_u8;              // bytes of the last segment
    bool                    sent_b;                 // the request of this step is out
    bool                    crc_b;
    bool                    last_b;
    bool                    busy_b;
    bool                    in_block_b;             // receiving segments of a block upload
    uint16_t                quiet_u16;              // ms since the last frame
    co_sdo_client_event_tst event_st;
};

chsm_result_ten co_sdo_client_top(chsm_tst *self, const cevent_tst *e_pst);
void co_sdo_client_add(co_node_tst* node_pst, co_sdo_client_tst* self, const sdo_par_tst* defaults_pst, uint32_t timeout_ms_u32);

/* False when the client is busy or this node may not talk. */
bool co_sdo_write(co_sdo_client_tst* self, uint8_t node_id_u8, uint32_t mlx_u32, const void* data_pv, uint32_t size_u32, bool block_b);
bool co_sdo_read(co_sdo_client_tst* self, uint8_t node_id_u8, uint32_t mlx_u32, void* data_pv, uint32_t capacity_u32, bool block_b);

static inline bool co_sdo_client_busy(const co_sdo_client_tst* self) { return self->busy_b; }

bool client_asked(chsm_tst *self, const cevent_tst *e_pst, uint8_t step_u8);
bool client_next(chsm_tst *self, const cevent_tst *e_pst, uint8_t next_u8);
void client_begin(chsm_tst *self, const cevent_tst *e_pst, uint8_t step_u8);
void client_cancel(chsm_tst *self, const cevent_tst *e_pst, uint32_t abort_u32);

#endif
