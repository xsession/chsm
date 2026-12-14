#ifndef CO_HEARTBEAT_H
#define CO_HEARTBEAT_H

#include "canopen.h"

/*
 * Watches the heartbeat of one other node (doc/heartbeat.html); one of these for each sub-index of 0x1016.
 * The watch begins with the first heartbeat. Emits SIG_CANOPEN_HEARTBEAT when the state of the node changes, and with
 * CO_NMT_STATE_UNKNOWN when it falls silent, which is also a communication error (0x8130) of this node.
 */

#define CO_HEARTBEAT_OF(NODE_ID, MS) (((uint32_t)(NODE_ID) << 16) | (MS))

typedef struct co_heartbeat_tst
{
    co_service_tst          super;
    uint32_t                watch_u32;              // 0x1016:n, bits 22..16 node, 15..0 time in ms
    uint32_t                default_u32;
    uint32_t                timer_u32;
    uint8_t                 state_u8;
    bool                    came_b;
    co_nmt_event_tst        event_st;
} co_heartbeat_tst;

chsm_result_ten co_heartbeat_top(chsm_tst *self, const cevent_tst *e_pst);
void co_heartbeat_add(co_node_tst* node_pst, co_heartbeat_tst* self, uint32_t default_u32);
uint32_t co_heartbeat_hook(od_access_tst* access_pst);

#endif
