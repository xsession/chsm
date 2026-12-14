#ifndef CO_LSS_H
#define CO_LSS_H

#include "canopen.h"

/*
 * Layer setting services (CiA 305): node id and bit rate over the bus, for devices without switches.
 *
 * Slave (doc/lss_slave.html): a node with the id CO_NODE_ID_UNCONFIGURED sends nothing until a master gives it one. The
 * new id counts after the next reset communication, or at once when the node had none.
 *
 * Master (doc/lss_master.html): one request at a time, the end is told by SIG_CANOPEN_LSS_DONE. co_lss_scan finds one
 * device without id, whatever it is, in about two seconds, and leaves it ready to be configured.
 */

typedef enum co_lss_op_ten
{
    CO_LSS_SELECT,
    CO_LSS_NODE_ID,
    CO_LSS_BITRATE,
    CO_LSS_STORE,
    CO_LSS_INQUIRE,             // value_u32 has the answer
    CO_LSS_SCAN,                // identity_au32 has the device
} co_lss_op_ten;

typedef struct co_lss_event_tst
{
    cevent_tst              super;
    co_lss_op_ten           op_en;
    bool                    ok_b;               // false: no answer, or the device says no
    uint8_t                 error_u8;           // of the device, 0 fine
    uint32_t                value_u32;
    uint16_t                kbit_u16;           // SIG_CANOPEN_LSS_BITRATE: 0 means stop sending, the new rate comes next
} co_lss_event_tst;

#define SIG_CANOPEN_LSS_BITRATE_TYPE    co_lss_event_tst
#define SIG_CANOPEN_LSS_DONE_TYPE       co_lss_event_tst

/* ---- slave ---- */

typedef struct co_lss_slave_tst
{
    co_service_tst          super;
    uint16_t                supported_u16;      // bit n: table index n of co_lss_kbit is possible
    /* keeps the new node id and bit rate for the next start; NULL: "not supported" */
    bool                    (*store)(struct co_lss_slave_tst* self, uint8_t node_id_u8, uint16_t kbit_u16);

    uint8_t                 node_id_u8;         // waits for reset communication
    uint8_t                 rate_index_u8;
    uint8_t                 mode_u8;            // what the master has asked for: 0 waiting, 1 configuration
    uint8_t                 matched_u8;         // steps of select and identify that fit so far
    uint8_t                 identified_u8;
    uint8_t                 scan_u8;            // part of the identity the fast scan is at
    uint16_t                delay_ms_u16;
    uint32_t                timer_u32;
    bool                    switch_b;
    co_lss_event_tst        event_st;
} co_lss_slave_tst;

chsm_result_ten co_lss_slave_top(chsm_tst *self, const cevent_tst *e_pst);
void co_lss_slave_add(co_node_tst* node_pst, co_lss_slave_tst* self, uint16_t supported_u16,
                      bool (*store)(co_lss_slave_tst* self, uint8_t node_id_u8, uint16_t kbit_u16));
void lss_tell_bitrate(chsm_tst *self, const cevent_tst *e_pst, uint8_t now_u8);

/* kbit/s of a table index, 0: there is none */
uint16_t co_lss_kbit(uint8_t index_u8);

/* ---- master ---- */

typedef struct co_lss_master_tst
{
    co_service_tst          super;
    uint32_t                timeout_ms_u32;     // for an answer; also the step of the scan
    uint32_t                identity_au32[4];   // of the last select or scan

    co_lss_op_ten           op_en;
    uint8_t                 request_au8[8];
    uint8_t                 step_u8;            // frames of a select, or bits and parts of a scan
    uint8_t                 part_u8;
    uint32_t                timer_u32;
    bool                    busy_b;
    bool                    sent_b;
    bool                    answered_b;
    bool                    ended_b;
    co_lss_event_tst        event_st;
} co_lss_master_tst;

chsm_result_ten co_lss_master_top(chsm_tst *self, const cevent_tst *e_pst);
void co_lss_master_add(co_node_tst* node_pst, co_lss_master_tst* self, uint32_t timeout_ms_u32);

/* Without an answer, sent at once: all devices into configuration (true) or back to waiting (false). */
bool co_lss_global(co_lss_master_tst* self, bool configuration_b);
bool co_lss_activate(co_lss_master_tst* self, uint16_t delay_ms_u16);

/* These return false when the master is busy. */
bool co_lss_select(co_lss_master_tst* self, const uint32_t identity_au32[4]);
bool co_lss_set_node_id(co_lss_master_tst* self, uint8_t node_id_u8);
bool co_lss_set_bitrate(co_lss_master_tst* self, uint8_t index_u8);
bool co_lss_store(co_lss_master_tst* self);
bool co_lss_inquire(co_lss_master_tst* self, uint8_t what_u8);      // 0 vendor, 1 product, 2 revision, 3 serial, 4 node id
bool co_lss_scan(co_lss_master_tst* self);

#endif
