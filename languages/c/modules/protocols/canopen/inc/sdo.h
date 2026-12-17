#ifndef SDO_H
#define SDO_H

#include "co_service.h"
#include "od.h"

/*
 * SDO server (doc/sdo.html): expedited, segmented and block transfers in both directions. The node has one built in, at
 * 0x600 and 0x580 plus the node id; more are added with sdo_server_add for the objects 0x1201...
 */

/* Segments per block a client may send before it waits for an answer, 1..127. Each is an event in the queue of the node. */
#ifndef SDO_BLOCK_SIZE
#define SDO_BLOCK_SIZE 7
#endif

/*
 * A block that stops before its end lost its last segments, or the answer to it was lost. After this many quiet
 * milliseconds the receiver confirms what it has, so the sender goes on without waiting for the timeout (like CANopenNode).
 */
#ifndef SDO_BLOCK_PAUSE_MS
#define SDO_BLOCK_PAUSE_MS 20
#endif

typedef struct sdo_par_tst
{
    uint32_t                cob_client_u32;     // sub 1, client to server
    uint32_t                cob_server_u32;     // sub 2, server to client
    uint8_t                 node_id_u8;         // sub 3, the other side
} sdo_par_tst;

typedef enum sdo_next_ten
{
    SDO_STAY,
    SDO_IDLE,
    SDO_SEGMENTED_DL,
    SDO_SEGMENTED_UL,
    SDO_BLOCK_DL,
    SDO_BLOCK_DL_END,
    SDO_BLOCK_UL_START,
    SDO_BLOCK_UL,
    SDO_BLOCK_UL_END,
} sdo_next_ten;

typedef struct sdo_tst
{
    /* PUBLIC */
    co_service_tst          super;
    sdo_par_tst             par_st;

    /* PRIVATE */
    const sdo_par_tst*      defaults_pst;
    const od_entry_tst*     active_obj_pst;
    uint32_t                mlx_u32;
    uint32_t                offset_u32;             // bytes of the object that are through
    uint32_t                size_u32;               // of the object, or announced by the client (0: not)
    uint32_t                block_start_u32;        // offset of the block that is not confirmed yet
    uint32_t                timer_u32;
    uint16_t                crc_u16;
    uint8_t                 next_u8;
    uint8_t                 toggle_u8;
    uint8_t                 block_size_u8;
    uint8_t                 sequence_u8;            // last segment of the block that came in order, or was sent
    uint8_t                 held_u8;                // segment_au8 is in use
    bool                    crc_b;
    bool                    last_b;
    bool                    in_block_b;             // receiving segments of a block download
    uint16_t                quiet_u16;              // ms since the last frame
    uint8_t                 held_au8[8];            // a short value
    uint8_t                 segment_au8[7];         // block download: the last segment, its length is not known yet
} sdo_tst;

chsm_result_ten sdo_top(chsm_tst *self, const cevent_tst *e_pst);

/* Server number 2 and up (0x1201...); the parameters are loaded from defaults_pst by every reset communication. */
void sdo_server_add(co_node_tst* node_pst, sdo_tst* self, const sdo_par_tst* defaults_pst);
uint32_t sdo_par_hook(od_access_tst* access_pst);

void sdo_enter(chsm_tst *self, const cevent_tst *e_pst);
bool sdo_next(chsm_tst *self, const cevent_tst *e_pst, uint8_t next_u8);
void sdo_abort_transfer(chsm_tst *self, const cevent_tst *e_pst, uint32_t abort_code_u32);

uint16_t co_crc(uint16_t crc_u16, const uint8_t* data_pu8, uint32_t size_u32);

#define CO_SDO_ABORT_TOGGLE_BIT_NOT_ALTERNATED  0x05030000
#define CO_SDO_ABORT_TIMEOUT                    0x05040000
#define CO_SDO_ABORT_INVALID_COMMAND            0x05040001
#define CO_SDO_ABORT_INVALID_BLOCK_SIZE         0x05040002
#define CO_SDO_ABORT_INVALID_SEQUENCE_NUM       0x05040003
#define CO_SDO_ABORT_CRC_ERROR                  0x05040004
#define CO_SDO_ABORT_OUT_OF_MEMORY              0x05040005
#define CO_SDO_ABORT_UNSUPPORTED_ACCESS         0x06010000
#define CO_SDO_ABORT_WRITE_ONLY_OBJECT          0x06010001
#define CO_SDO_ABORT_READ_ONLY_OBJECT           0x06010002
#define CO_SDO_ABORT_OBJECT_NOT_FOUND           0x06020000
#define CO_SDO_ABORT_CANT_MAP_TO_PDO            0x06040041
#define CO_SDO_ABORT_PDO_LENGTH_LIMIT           0x06040042
#define CO_SDO_ABORT_PARAMETER_INCOMPATIBLE     0x06040043
#define CO_SDO_ABORT_INTERNAL_INCOMPATIBLITY    0x06040047
#define CO_SDO_ABORT_HW_ERROR                   0x06060000
#define CO_SDO_ABORT_LENGTH_MISMATCH            0x06070010
#define CO_SDO_ABORT_LENGTH_TOO_HIGH            0x06070012
#define CO_SDO_ABORT_LENGTH_TOO_LOW             0x06070013
#define CO_SDO_ABORT_SUBINDEX_NOT_EXISTS        0x06090011
#define CO_SDO_ABORT_INVALID_VALUE              0x06090030
#define CO_SDO_ABORT_VALUE_TOO_HIGH             0x06090031
#define CO_SDO_ABORT_VALUE_TOO_LOW              0x06090032
#define CO_SDO_ABORT_MAX_VALUE_LESS_THAN_MIN    0x06090036
#define CO_SDO_ABORT_RESOURCE_NOT_AVAILABLE     0x060A0023
#define CO_SDO_ABORT_GENERAL_ERROR              0x08000000
#define CO_SDO_ABORT_STORE_ERROR                0x08000020
#define CO_SDO_ABORT_LOCAL_STORE_ERROR          0x08000021
#define CO_SDO_ABORT_STATE_STORE_ERROR          0x08000022
#define CO_SDO_ABORT_NO_OBJ_DICT                0x08000023
#define CO_SDO_ABORT_NO_DATA                    0x08000024

#endif
