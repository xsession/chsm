#ifndef CO_MASTER_H
#define CO_MASTER_H

#include "canopen.h"
#include "co_sdo_client.h"

/*
 * NMT master: one co_remote_tst for every node it manages (doc/remote.html), after the boot procedure of CiA 302-2 in
 * short. The node is asked for its device type and identity, gets its configuration, is started and then watched by
 * heartbeat or by node guarding. A node that falls silent or starts anew goes through it again.
 *
 * All share one SDO client. Values that are 0 in the description are not checked.
 */

typedef struct co_remote_write_tst
{
    uint32_t                mlx_u32;
    uint32_t                value_u32;
    uint8_t                 size_u8;                // 1, 2 or 4
} co_remote_write_tst;

typedef enum co_remote_state_ten
{
    CO_REMOTE_ABSENT,
    CO_REMOTE_IDENTIFYING,
    CO_REMOTE_CONFIGURING,
    CO_REMOTE_RUNNING,
    CO_REMOTE_LOST,                 // no heartbeat, no answer to guarding
    CO_REMOTE_WRONG,                // another device than expected; value_u32 is what it said, mlx_u32 where
    CO_REMOTE_REFUSED,              // a configuration value was refused: mlx_u32, value_u32 is the abort code
} co_remote_state_ten;

typedef struct co_remote_cfg_tst
{
    uint8_t                     node_id_u8;
    uint32_t                    device_type_u32;
    uint32_t                    identity_au32[4];
    const co_remote_write_tst*  writes_ast;
    uint8_t                     write_count_u8;
    uint16_t                    heartbeat_ms_u16;   // 0x1017 of the node is set to this, lost after three; 0: none
    uint16_t                    guard_ms_u16;       // node guarding, when there is no heartbeat
    uint8_t                     life_factor_u8;
    uint16_t                    retry_ms_u16;       // pause between two tries to reach it
    bool                        wait_for_start_b;   // do not start it: co_remote_start does
} co_remote_cfg_tst;

typedef struct co_remote_tst co_remote_tst;

typedef struct co_remote_event_tst
{
    cevent_tst                  super;
    co_remote_tst*              remote_pst;
    uint8_t                     node_id_u8;
    co_remote_state_ten         state_en;
    uint32_t                    mlx_u32;
    uint32_t                    value_u32;
} co_remote_event_tst;

#define SIG_CANOPEN_REMOTE_TYPE co_remote_event_tst

struct co_remote_tst
{
    /* PUBLIC */
    co_service_tst              super;
    const co_remote_cfg_tst*    config_pst;
    co_sdo_client_tst*          client_pst;
    co_remote_state_ten         state_en;
    uint8_t                     nmt_state_u8;       // what the node says, CO_NMT_STATE_UNKNOWN

    /* PRIVATE */
    uint32_t                    timer_u32;
    uint32_t                    guard_timer_u32;
    uint32_t                    value_u32;
    uint8_t                     step_u8;
    uint8_t                     missed_u8;
    bool                        waiting_b;          // for the client
    bool                        ended_b;            // all steps are done
    bool                        failed_b;
    bool                        silent_b;           // the step ended without an answer
    bool                        bootup_b;
    bool                        toggle_b;
    bool                        started_b;
    co_remote_event_tst         event_st;
};

chsm_result_ten co_remote_top(chsm_tst *self, const cevent_tst *e_pst);
void co_remote_add(co_node_tst* node_pst, co_remote_tst* self, const co_remote_cfg_tst* config_pst, co_sdo_client_tst* client_pst);
void co_remote_start(co_remote_tst* self);

void remote_tell(chsm_tst *self, const cevent_tst *e_pst, uint8_t state_u8);

#endif
