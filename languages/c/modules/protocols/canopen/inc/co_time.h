#ifndef CO_TIME_H
#define CO_TIME_H

#include "canopen.h"

/*
 * Network time (doc/time.html): TIME_OF_DAY, milliseconds after midnight and days since 1984-01-01. Runs on by itself
 * between two messages. A producer (bit 30 of 0x1012) sends it every period_ms_u32 once the application has set it.
 */

typedef struct co_time_of_day_tst
{
    uint32_t                ms_u32;
    uint16_t                days_u16;
} co_time_of_day_tst;

typedef struct co_time_event_tst
{
    cevent_tst              super;
    co_time_of_day_tst      time_st;
} co_time_event_tst;

#define SIG_CANOPEN_TIME_TYPE co_time_event_tst

typedef struct co_time_tst
{
    co_service_tst          super;
    uint32_t                cob_id_u32;             // 0x1012: bit 31 this node consumes, bit 30 it produces
    uint32_t                period_ms_u32;
    co_time_of_day_tst      now_st;
    uint32_t                default_u32;
    uint32_t                timer_u32;
    bool                    set_b;
    co_time_event_tst       event_st;
} co_time_tst;

chsm_result_ten co_time_top(chsm_tst *self, const cevent_tst *e_pst);
void co_time_add(co_node_tst* node_pst, co_time_tst* self, uint32_t default_u32, uint32_t period_ms_u32);
void co_time_set(co_time_tst* self, co_time_of_day_tst time_st);
uint32_t co_time_hook(od_access_tst* access_pst);

#endif
