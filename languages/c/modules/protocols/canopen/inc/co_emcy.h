#ifndef CO_EMCY_H
#define CO_EMCY_H

#include "canopen.h"

/*
 * Emergencies (doc/emcy.html): every error is sent once when it comes and once, as "error reset", when it goes. The
 * error register 0x1001 has the bits of all errors that are there, 0x1003 the last codes. Frames of other nodes become
 * SIG_CANOPEN_EMCY when their COB-ID is in 0x1028, or of all nodes when listen_all_b is set.
 */

#ifndef CO_ERROR_HISTORY
#define CO_ERROR_HISTORY 8
#endif
#ifndef CO_ERROR_MAX            // errors at the same time
#define CO_ERROR_MAX 8
#endif

typedef struct co_emcy_par_tst
{
    uint32_t                cob_id_u32;             // 0x1014
    uint16_t                inhibit_100us_u16;      // 0x1015
    const uint32_t*         consumers_pu32;         // 0x1028:1...
    uint8_t                 consumer_count_u8;
    bool                    listen_all_b;
} co_emcy_par_tst;

typedef struct co_emcy_event_tst
{
    cevent_tst              super;
    uint8_t                 node_id_u8;             // of the sender; 0 when the COB-ID is not 0x80 + node
    uint16_t                cob_id_u16;
    uint16_t                code_u16;
    uint8_t                 register_u8;
    uint8_t                 info_au8[5];
} co_emcy_event_tst;

#define SIG_CANOPEN_EMCY_TYPE co_emcy_event_tst

typedef struct co_error_tst
{
    uint16_t                code_u16;
    uint8_t                 register_u8;
    uint8_t                 flags_u8;
    uint16_t                order_u16;              // frames go out in the order things happened
    uint8_t                 info_au8[5];
} co_error_tst;

typedef struct co_emcy_tst
{
    co_service_tst          super;
    co_emcy_par_tst         par_st;
    uint8_t                 error_register_u8;                      // 0x1001
    uint8_t                 history_count_u8;                       // 0x1003:0
    uint32_t                history_au32[CO_ERROR_HISTORY];         // 0x1003:1...

    const co_emcy_par_tst*  defaults_pst;
    co_error_tst            errors_ast[CO_ERROR_MAX];
    co_emcy_event_tst       event_st;
    uint32_t                timer_u32;
    uint16_t                order_u16;
} co_emcy_tst;

chsm_result_ten co_emcy_top(chsm_tst *self, const cevent_tst *e_pst);
void co_emcy_add(co_node_tst* node_pst, co_emcy_tst* self, const co_emcy_par_tst* defaults_pst);
uint32_t co_emcy_par_hook(od_access_tst* access_pst);           // 0x1014
uint32_t co_emcy_history_hook(od_access_tst* access_pst);       // 0x1003

/* co_error_set and co_error_clear (canopen.h) come here. */
void co_emcy_set(co_emcy_tst* self, uint16_t code_u16, uint8_t register_u8, const uint8_t* info_pu8);
void co_emcy_clear(co_emcy_tst* self, uint16_t code_u16, uint8_t detail_u8);

#endif
