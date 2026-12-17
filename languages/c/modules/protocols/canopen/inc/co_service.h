#ifndef CO_SERVICE_H
#define CO_SERVICE_H

#include <stdbool.h>
#include <stdint.h>
#include "crf.h"
#include "can_if.h"
#include "sys_if.h"
#include "signal_classes_modules.h"

/*
 * Every CANopen service (SDO server, a PDO, the heartbeat of one node...) is a small state machine of its own, drawn in
 * doc/<service>.html. The node passes each frame, each millisecond and the signals below to all of them at once, in the
 * order they were added; they have no event queue. What a service wants to tell the application it emits through the
 * send function of the node.
 */

typedef struct co_node_tst co_node_tst;
typedef struct co_service_tst co_service_tst;

struct co_service_tst
{
    chsm_tst            super;
    co_node_tst*        node_pst;
    co_service_tst*     next_pst;
    chsm_state_tpft     top_pft;
};

typedef enum canopen_internal_signals_ten
{
    SIG_I_CANOPEN_SYNC = SIGNAL_FROM_CLASS(CRF_SIGNAL_CLASS_MOD_INTERNAL),  // a SYNC was received or produced
    SIG_I_CANOPEN_NMT,                                                      // the NMT state of this node has changed
    SIG_I_CANOPEN_RESET,                                                    // reset communication: parameters are the defaults again
} canopen_internal_signals_ten;

/* Adds a service to the node. Call it before chsm_init of the node. */
void co_service_add(co_node_tst* node_pst, co_service_tst* service_pst, chsm_state_tpft top_pft);

/* COB-ID parameters: 11 bits and the flags of CiA 301 */
#define CO_COB_INVALID      0x80000000u     // PDO, SDO, EMCY: does not exist
#define CO_COB_FLAG30       0x40000000u     // SYNC, TIME: this node produces it; TPDO: no remote requests
#define CO_COB_EXTENDED     0x20000000u     // 29 bit identifier: not supported
#define CO_COB_PLUS_NODE    0x10000000u     // only in defaults: the node id is added when they are loaded
#define CO_COB_ID(COB)      ((uint16_t)((COB) & 0x7FF))
#define CO_COB(BASE)        ((uint32_t)(BASE) | CO_COB_PLUS_NODE)

uint32_t co_cob(uint32_t default_u32, uint8_t node_id_u8);

/* Frames as bytes, so nothing depends on the byte order of the processor. */
static inline uint16_t co_frame_id(const can_frame_tst* f_pst)    { return f_pst->header_un.bit_st.id_u12; }
static inline uint8_t  co_frame_dlc(const can_frame_tst* f_pst)   { return f_pst->header_un.bit_st.dlc_u4; }
static inline bool     co_frame_rtr(const can_frame_tst* f_pst)   { return f_pst->header_un.bit_st.rtr_u1; }
static inline bool     co_frame_is(const can_frame_tst* f_pst, uint32_t cob_u32)
{
    return (0 == (cob_u32 & CO_COB_INVALID)) && (co_frame_id(f_pst) == CO_COB_ID(cob_u32)) && !co_frame_rtr(f_pst);
}
void     co_frame_data(const can_frame_tst* f_pst, uint8_t* data_pu8);

/* Sends a frame through the node; false when there is no free event (try again later). */
bool     co_send_frame(void* service_pv, uint16_t id_u16, const uint8_t* data_pu8, uint8_t dlc_u8);
bool     co_send_remote_request(void* service_pv, uint16_t id_u16, uint8_t dlc_u8);

static inline uint16_t co_u16(const uint8_t* p)             { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static inline uint32_t co_u32(const uint8_t* p)             { return co_u16(p) | ((uint32_t)co_u16(p + 2) << 16); }
static inline void     co_put_u16(uint8_t* p, uint16_t v)   { p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)(v >> 8); }
static inline void     co_put_u32(uint8_t* p, uint32_t v)   { co_put_u16(p, (uint16_t)(v & 0xFFFF)); co_put_u16(p + 2, (uint16_t)(v >> 16)); }

#define CO_NODE(SERVICE)    (((co_service_tst *)(SERVICE))->node_pst)

#endif
