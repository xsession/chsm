#ifndef CANOPEN_H
#define CANOPEN_H

#include <stdint.h>
#include "crf.h"
#include "co_service.h"
#include "od.h"
#include "sdo.h"
#include "signal_classes_modules.h"

/*
 * A CANopen node (CiA 301, CiA 305): the node machine (doc/canopen.html) with NMT, boot-up, heartbeat and the services
 * that are built in (node guarding and the SDO server). All others are added as needed:
 *
 *      co_pdo.h        receive and transmit PDOs
 *      co_sync.h       SYNC consumer and producer
 *      co_time.h       TIME consumer and producer
 *      co_emcy.h       emergency producer and consumer, error register and history
 *      co_heartbeat.h  watching the heartbeat of other nodes
 *      co_sdo_client.h reading and writing the dictionary of other nodes
 *      co_master.h     NMT master: starts other nodes, checks and configures them, watches them
 *      co_lss.h        node id and bit rate over the bus, LSS slave and master
 *      co_storage.h    store and restore parameters (0x1010, 0x1011)
 *
 * The application gives the node SIG_CAN_FRAME and SIG_SYS_TICK_1ms events and gets frames and the signals below from
 * its send function. tools/co_od.py makes the object dictionary from an EDS file.
 */

typedef enum canopen_signals_ten
{
    /* Node guarding: the master has begun, or stopped, to ask */
    SIG_CANOPEN_NG_ACTIVE = SIGNAL_FROM_CLASS(SIG_CLASS_CANOPEN),
    SIG_CANOPEN_NG_INACTIVE,
    SIG_CANOPEN_NMT_STATE,      // this node has changed its state: co_nmt_event_tst
    SIG_CANOPEN_SYNC,           // co_sync_event_tst
    SIG_CANOPEN_TIME,           // co_time_event_tst
    SIG_CANOPEN_RPDO,           // a receive PDO was written into the dictionary: co_pdo_event_tst
    SIG_CANOPEN_RPDO_LATE,      // its deadline passed: co_pdo_event_tst
    SIG_CANOPEN_EMCY,           // emergency of another node: co_emcy_event_tst
    SIG_CANOPEN_HEARTBEAT,      // another node is there, gone, or has changed its state: co_nmt_event_tst
    SIG_CANOPEN_SDO_DONE,       // an SDO client has finished: co_sdo_client_event_tst
    SIG_CANOPEN_REMOTE,         // master: a managed node has reached a new state: co_remote_event_tst
    SIG_CANOPEN_LSS_BITRATE,    // set the controller to this bit rate: co_lss_event_tst
    SIG_CANOPEN_LSS_DONE,       // LSS master: answer or no answer: co_lss_event_tst
} canopen_signals_ten;

typedef struct co_nmt_event_tst
{
    cevent_tst      super;
    uint8_t         node_id_u8;
    uint8_t         state_u8;       // CO_NMT_STATE_..., CO_NMT_STATE_UNKNOWN: no heartbeat
} co_nmt_event_tst;

#define SIG_CANOPEN_NG_ACTIVE_TYPE      cevent_tst
#define SIG_CANOPEN_NG_INACTIVE_TYPE    cevent_tst
#define SIG_CANOPEN_NMT_STATE_TYPE      co_nmt_event_tst
#define SIG_CANOPEN_HEARTBEAT_TYPE      co_nmt_event_tst

/*
 * Parameters of the communication profile that belong to the node. Reset communication loads them from
 * co_node_cfg_tst.defaults_pst; the dictionary points to the copy in the node.
 */
typedef struct co_comm_tst
{
    uint32_t        device_type_u32;            // 0x1000
    uint16_t        guard_time_ms_u16;          // 0x100C
    uint8_t         life_time_factor_u8;        // 0x100D
    uint16_t        heartbeat_ms_u16;           // 0x1017
    uint32_t        identity_au32[4];           // 0x1018: vendor, product, revision, serial
    uint8_t         error_behaviour_u8;         // 0x1029:1: 0 pre-operational, 1 no change, 2 stopped
} co_comm_tst;

struct co_storage_tst;
struct co_emcy_tst;
struct co_sync_tst;

typedef struct co_node_cfg_tst
{
    uint8_t                 node_id_u8;             // 1..127, or CO_NODE_ID_UNCONFIGURED
    uint16_t                guard_time_ms_u16;      // used when there is no defaults_pst
    uint16_t                life_time_factor_u16;   // used when there is no defaults_pst
    uint32_t                sdo_timeout_ms_u32;     // 0: the SDO server waits for ever
    object_dictionary_tst*  od_pst;
    const co_comm_tst*      defaults_pst;           // NULL: everything 0
    bool                    start_by_itself_b;      // operational after boot-up without a master
    struct co_storage_tst*  storage_pst;            // NULL: nothing is stored
} co_node_cfg_tst;

/* Node guarding and life guarding, the side of the guarded node (doc/guarding.html) */
typedef struct co_guarding_tst
{
    co_service_tst          super;
    uint32_t                timer_u32;
    bool                    asked_b;
    bool                    toggle_b;
} co_guarding_tst;

struct co_node_tst
{
    /* PUBLIC */
    chsm_tst                super;
    co_node_cfg_tst         config_st;
    co_comm_tst             comm_st;

    /* PRIVATE */
    sdo_tst                 sdo_st;
    co_guarding_tst         guarding_st;
    co_service_tst*         services_pst;
    struct co_emcy_tst*     emcy_pst;
    struct co_sync_tst*     sync_pst;

    uint8_t                 nmt_state_u8;
    uint8_t                 command_u8;             // NMT command that waits to be done
    uint8_t                 node_id_u8;             // the one in use; config_st.node_id_u8 is taken by reset communication
    uint8_t                 raised_u8;              // internal signals for the services
    uint8_t                 sync_counter_u8;
    bool                    bootup_due_b;
    bool                    start_due_b;            // start_by_itself_b, until the node is in pre-operational
    uint32_t                heartbeat_timer_u32;
    co_nmt_event_tst        nmt_event_st;
};

chsm_result_ten co_node_top(chsm_tst *self, const cevent_tst  *e_pst);
chsm_result_ten co_guarding_top(chsm_tst *self, const cevent_tst  *e_pst);

/* NMT command from inside the node (CO_NMT_CMD_...); done with the next event. */
void co_node_command(co_node_tst* self, uint8_t command_u8);
/* Sends an NMT command as master; node 0 is all nodes, with this one. */
bool co_nmt_send(co_node_tst* self, uint8_t command_u8, uint8_t node_id_u8);

/*
 * Reports and takes back an error. info_pu8 (5 bytes or NULL) goes into the frame; its first byte, the detail, tells
 * errors with the same code apart: the number of a PDO, the id of a lost node. Without the emergency service only
 * the error behaviour (0x1029) happens.
 */
void co_error_set(co_node_tst* self, uint16_t code_u16, uint8_t register_u8, const uint8_t* info_pu8);
void co_error_clear(co_node_tst* self, uint16_t code_u16, uint8_t detail_u8);

/* for the services */
void co_raise(co_node_tst* self, signal_t sig);
void co_command_guarded(co_node_tst* self, uint8_t command_u8);
static inline bool co_is_operational(const co_node_tst* self);
static inline bool co_is_talking(const co_node_tst* self);
void co_node_tick(chsm_tst *self, const cevent_tst *e_pst);
void co_enter(chsm_tst *self, const cevent_tst *e_pst, uint8_t state_u8);
bool co_commanded(chsm_tst *self, const cevent_tst *e_pst, uint8_t command_u8);

#define CO_NODE_ID_UNCONFIGURED     0xFF

/* Broadcast COB-IDs */
#define CO_NMT_BROADCAST_ID         0x000
#define CO_SYNC_BROADCAST_ID        0x080
#define CO_TIME_BROADCAST_ID        0x100
#define CO_LSS_SLAVE_ID             0x7E4
#define CO_LSS_MASTER_ID            0x7E5

/* Function base COB-IDs. The node id must be added to generate a valid COB-ID*/
#define CO_EMCY                     0x080
#define CO_PDO1_TX                  0x180
#define CO_PDO1_RX                  0x200
#define CO_PDO2_TX                  0x280
#define CO_PDO2_RX                  0x300
#define CO_PDO3_TX                  0x380
#define CO_PDO3_RX                  0x400
#define CO_PDO4_TX                  0x480
#define CO_PDO4_RX                  0x500
#define CO_SDO_TX                   0x580
#define CO_SDO_RX                   0x600
#define CO_NMT                      0x700


#define CO_NMT_CMD_NONE             0x00
#define CO_NMT_CMD_START            0x01
#define CO_NMT_CMD_STOP             0x02
#define CO_NMT_CMD_PREOP            0x80
#define CO_NMT_CMD_RESET            0x81
#define CO_NMT_CMD_RESET_COMM       0x82

#define CO_NMT_STATE_PREOP          0x7f
#define CO_NMT_STATE_BOOTUP         0x00
#define CO_NMT_STATE_OPERATIONAL    0x05
#define CO_NMT_STATE_STOPPED        0x04
#define CO_NMT_STATE_UNKNOWN        0xFF

/* Emergency codes of CiA 301 that the services report */
#define CO_ERR_COMMUNICATION        0x8100
#define CO_ERR_CAN_OVERRUN          0x8110
#define CO_ERR_CAN_PASSIVE          0x8120
#define CO_ERR_GUARDING             0x8130      // life guarding or heartbeat
#define CO_ERR_BUS_OFF_RECOVERED    0x8140
#define CO_ERR_PDO_LENGTH           0x8210
#define CO_ERR_PDO_LENGTH_EXCEEDED  0x8220
#define CO_ERR_SYNC_LENGTH          0x8240
#define CO_ERR_RPDO_TIMEOUT         0x8250

/* Bits of the error register, 0x1001 */
#define CO_ERR_REG_GENERIC          0x01
#define CO_ERR_REG_CURRENT          0x02
#define CO_ERR_REG_VOLTAGE          0x04
#define CO_ERR_REG_TEMPERATURE      0x08
#define CO_ERR_REG_COMMUNICATION    0x10
#define CO_ERR_REG_PROFILE          0x20
#define CO_ERR_REG_MANUFACTURER     0x80

static inline bool co_is_operational(const co_node_tst* self)
{
    return CO_NMT_STATE_OPERATIONAL == self->nmt_state_u8;
}

/* SDO, SYNC, TIME and EMCY work in both of these states. */
static inline bool co_is_talking(const co_node_tst* self)
{
    return co_is_operational(self) || (CO_NMT_STATE_PREOP == self->nmt_state_u8);
}

#endif
