#ifndef CO_PDO_H
#define CO_PDO_H

#include "canopen.h"

/*
 * Process data objects. Receive PDOs (doc/rpdo.html, objects 0x1400 and 0x1600) write frames into the dictionary,
 * transmit PDOs (doc/tpdo.html, 0x1800 and 0x1A00) send variables of it. Mapping is in whole bytes, up to
 * CO_PDO_MAX_OBJECTS objects per PDO; a receive PDO may skip bytes with the dummy objects 0x0001 to 0x0007.
 */

#ifndef CO_PDO_MAX_OBJECTS
#define CO_PDO_MAX_OBJECTS 8
#endif

#define CO_PDO_MAP(INDEX, SUB, BITS) (((uint32_t)(INDEX) << 16) | ((uint32_t)(SUB) << 8) | (BITS))

typedef struct co_pdo_par_tst
{
    uint16_t                number_u16;             // 1..512 stands for 0x1400 + number - 1 (for events and errors)
    uint32_t                cob_id_u32;             // sub 1
    uint8_t                 type_u8;                // sub 2: 0 to 240 SYNC, 252/253 remote request, 254/255 events
    uint16_t                inhibit_100us_u16;      // sub 3, transmit
    uint16_t                event_ms_u16;           // sub 5: period, or the deadline of a receive PDO
    uint8_t                 sync_start_u8;          // sub 6, transmit
    uint8_t                 map_count_u8;           // 0x1600 / 0x1A00 sub 0
    uint32_t                map_au32[CO_PDO_MAX_OBJECTS];
} co_pdo_par_tst;

typedef struct co_pdo_event_tst
{
    cevent_tst              super;
    uint16_t                number_u16;
} co_pdo_event_tst;

#define SIG_CANOPEN_RPDO_TYPE       co_pdo_event_tst
#define SIG_CANOPEN_RPDO_LATE_TYPE  co_pdo_event_tst

typedef struct co_pdo_tst
{
    /* PUBLIC */
    co_service_tst          super;
    co_pdo_par_tst          par_st;
    bool                    on_change_b;            // transmit: the machine looks every millisecond whether the data changed

    /* PRIVATE */
    const co_pdo_par_tst*   defaults_pst;
    const od_entry_tst*     entries_apst[CO_PDO_MAX_OBJECTS];
    co_pdo_event_tst        event_st;
    uint32_t                event_timer_u32;
    uint32_t                inhibit_timer_u32;
    uint8_t                 data_au8[8];            // last frame
    uint8_t                 size_u8;                // bytes of the mapping
    uint8_t                 sync_count_u8;
    bool                    transmit_b;
    bool                    requested_b;            // data is to be sent
    bool                    received_b;             // data waits for the SYNC, or has just come
    bool                    wait_start_b;           // for the SYNC with the number of sub 6
} co_pdo_tst;

chsm_result_ten co_tpdo_top(chsm_tst *self, const cevent_tst *e_pst);
chsm_result_ten co_rpdo_top(chsm_tst *self, const cevent_tst *e_pst);

void co_tpdo_add(co_node_tst* node_pst, co_pdo_tst* self, const co_pdo_par_tst* defaults_pst);
void co_rpdo_add(co_node_tst* node_pst, co_pdo_tst* self, const co_pdo_par_tst* defaults_pst);

/* The data of an event driven PDO has something new: send it as soon as the inhibit time allows. */
void co_tpdo_request(co_pdo_tst* self);

/* Dictionary entries for par_st (hook and context): checks the rules of CiA 301 for changing a PDO. */
uint32_t co_pdo_par_hook(od_access_tst* access_pst);

#endif
