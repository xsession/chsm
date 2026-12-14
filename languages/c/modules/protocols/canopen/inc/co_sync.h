#ifndef CO_SYNC_H
#define CO_SYNC_H

#include "canopen.h"

/*
 * SYNC (doc/sync.html): consumer, and producer when bit 30 of 0x1005 is set. The period has the resolution of the tick,
 * 1 ms. The PDOs follow every SYNC; the window 0x1007 says how long after it synchronous PDOs are still taken.
 */

typedef struct co_sync_par_tst
{
    uint32_t                cob_id_u32;             // 0x1005
    uint32_t                period_us_u32;          // 0x1006
    uint32_t                window_us_u32;          // 0x1007, 0: no limit
    uint8_t                 overflow_u8;            // 0x1019, 0: without counter, otherwise 2..240
} co_sync_par_tst;

typedef struct co_sync_event_tst
{
    cevent_tst              super;
    uint8_t                 counter_u8;
} co_sync_event_tst;

#define SIG_CANOPEN_SYNC_TYPE co_sync_event_tst

typedef struct co_sync_tst
{
    co_service_tst          super;
    co_sync_par_tst         par_st;
    const co_sync_par_tst*  defaults_pst;
    co_sync_event_tst       event_st;
    uint32_t                timer_us_u32;
    bool                    came_b;
    bool                    window_open_b;
} co_sync_tst;

chsm_result_ten co_sync_top(chsm_tst *self, const cevent_tst *e_pst);
void co_sync_add(co_node_tst* node_pst, co_sync_tst* self, const co_sync_par_tst* defaults_pst);
uint32_t co_sync_par_hook(od_access_tst* access_pst);

bool co_sync_counts(const co_node_tst* node_pst);
bool co_sync_window_open(const co_node_tst* node_pst);

#endif
