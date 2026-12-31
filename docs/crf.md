# The CRF library

CRF (C Reactive Framework) runs the state machines that CHSM generates as **CRF-based** C. It gives every machine a
queue for its events, memory for events that carry data, and a loop that hands out one event after the other. It is
plain C, needs no operating system and never calls `malloc`. The code is in `languages/c/c_rf`.

You do not need it for a **simple** machine: that one is called directly. The difference is in the
[reference](reference.md#simple-or-crf-based).

## Start with a module that works

```bash
chsm new bell --kind crf
cmake -B bell/build -S bell -DCRF_DIR=<chsm>/languages/c/c_rf
cmake --build bell/build
cd bell/build && ctest
```

`<chsm>` is the folder of this repository, as a full path. The comment at the top of `bell/inc/bell.h` shows the calls
that your program needs, and `bell/test/main.c` is a complete program that makes them.

| File | Yours? | Content |
| --- | --- | --- |
| `inc/bell.h` | yes, written once | signals, event types, the struct of the machine, the lengths of its queues |
| `src/bell_functions.c` | yes, written once | the constructor, the actions and the guards |
| `src/bell.c`, `inc/bell_functions.h` | no, written anew every time | the states, and the prototypes of the functions |

To use the library in a build of your own, compile the files of `languages/c/c_rf/src` and add
`languages/c/c_rf/inc` to the include path.

## The parts

| Header | Type | What it is |
| --- | --- | --- |
| `cevent.h` | `cevent_tst` | an event: a signal, and a count of the queues it waits in |
| `cqueue.h` | `cqueue_tst` | a queue of pointers to events |
| `cpool.h` | `cpool_tst` | a pool: memory for events of one size |
| `chsm.h` | `chsm_tst` | a machine: its state, an event queue and a defer queue |
| `crf.h` | `crf_tst` | all machines and pools of a program, and the loop |
| `cvalue.h`, `cbits.h` | `cvalue_tst`, `cbits_tst` | make events from a number or from bits ([below](#events-from-values-and-bits)) |
| `chsm_cfg.h` | | the settings ([below](#settings)) |

An event is handled to its end before the next one begins (*run to completion*). The generator works out the exit and
entry actions of every transition beforehand, so the library knows nothing of nested states: the current state is one
function, and an event is one call of it.

## An event with data

This program compiles as it is. An interrupt sends values to a machine that adds them up. The machine is written by
hand here to show every part; normally CHSM generates `meter_top` and `meter_run`.

```c
#include <stdio.h>
#include "crf.h"

enum { SIG_ADC_READY = SIGNAL_FROM_CLASS(CRF_SIGNAL_CLASS_START), SIG_TICK };

typedef struct {
    cevent_tst super;                       /* has to be the first */
    int16_t    value;
} adc_event_tst;

#define SIG_ADC_READY_TYPE adc_event_tst    /* for CRF_NEW() and CRF_SIG_VAR() */

typedef struct {
    chsm_tst          super;                /* has to be the first */
    const cevent_tst *events_apst[8 + 4];   /* the event queue, then the defer queue */
    int32_t           sum;
} meter_tst;

crf_tst crf;                                /* the macros of crf.h use this name */
static meter_tst meter;
static chsm_tst *machines_apst[] = {&meter.super, NULL};

static _Alignas(adc_event_tst) uint8_t pool_buffer[8 * sizeof(adc_event_tst)];
static cpool_tst pools_ast[1];

static chsm_result_ten meter_run(chsm_tst *self, const cevent_tst *e_pst)
{
    switch (e_pst->sig)
    {
        case SIG_ADC_READY:
        {
            CRF_SIG_VAR(SIG_ADC_READY, adc_pst, e_pst);
            ((meter_tst *)self)->sum += adc_pst->value;
            return chsm_handled(self);
        }
    }
    return chsm_ignored(self);
}

static chsm_result_ten meter_top(chsm_tst *self, const cevent_tst *e_pst)
{
    return e_pst->sig == C_SIG_INIT ? chsm_transition(self, meter_run) : chsm_ignored(self);
}

void adc_isr(int16_t value)                 /* may be an interrupt */
{
    adc_event_tst *e_pst = CRF_NEW(SIG_ADC_READY);

    if (NULL == e_pst) return;              /* the pool is empty */
    e_pst->value = value;
    if (cqueue_put(&meter.super.event_q_st, &e_pst->super) < 0)
        CRF_GC(e_pst);                      /* the queue is full: give the memory back */
}

int main(void)
{
    cpool_init(&pools_ast[0], pool_buffer, sizeof(adc_event_tst), 8);
    chsm_ctor(&meter.super, meter_top, meter.events_apst, 8, 4);
    crf_init(&crf, machines_apst, pools_ast, 1);
    chsm_init(&meter.super);

    adc_isr(20);
    adc_isr(22);
    while (CRF_STEP()) {}                   /* in a program: the main loop, then sleep */
    printf("%d\n", (int)meter.sum);         /* 42 */
    return 0;
}
```

The program defines the variable `crf` itself; the library only declares it.

## Rules

**Signals.** 0 and 1 are taken (`C_SIG_NONE`, `C_SIG_INIT`). Give every module a class of its own, 2 or higher
(`CRF_SIGNAL_CLASS_START`): `SIGNAL_FROM_CLASS(3)` is 300, and a class has room for 100 signals.

**Queues.** The length is a power of two; 0 means no queue. `chsm_ctor` gets one array for both queues: first the
event queue, then the defer queue.

**A full queue loses the event.** `cqueue_put` then returns -1 and adds one to `fault_cnt` of the queue. `CRF_POST` has no
result, so use `cqueue_put` where you must know, and give an event from a pool back with `CRF_GC` as above. Otherwise its
memory is lost for good.

**Events without data** can be constants. They come from no pool and are never freed:

```c
static const cevent_tst tick_st = {.sig = SIG_TICK};

CRF_POST(&tick_st, &meter);
```

`CRF_POST` takes the machine itself as the queue, because its event queue is the first thing in it.

**Pools.** `CRF_NEW` takes the first pool whose blocks are large enough and that has a free one, so put the pools in the
order of their size, the smallest first. A program can have up to 15 pools; a pool has less than 64 KB. The buffer needs
the alignment of its events, and a block at least 2 bytes. `CRF_NEW` returns `NULL` when nothing is free.

**Freeing** is done by `crf_step()`: an event from a pool goes back when it is handled and waits in no other queue. The
same event may therefore be put into several queues. Do not keep a pointer to an event after its handler has returned.

**Defer and recall.** `chsm_defer()` puts the present event into the defer queue. `chsm_recall()` moves all deferred events
to the front of the event queue, in their old order. Both can be written into the drawing as actions.

**Sending from a machine.** `CRF_EMIT(event)` calls the function `send` of the machine. It does nothing until the
program sets one with `CRF_SET_SEND_FUNC(&meter, my_send)`; that function decides which queues get the event.
`CRF_POST_TO_SELF(event)` puts an event at the front of the machine's own queue.

!!! warning
    `crf_publish()` is an empty function: publish and subscribe is not written yet. Send with `CRF_POST` or `CRF_EMIT`.

## Interrupts and threads

| Function | From an interrupt |
| --- | --- |
| `cqueue_put`, `CRF_POST` | yes |
| `cpool_new`, `CRF_NEW` | yes |
| `cpool_gc`, `CRF_GC` | only when all events of this pool are taken in interrupts, as in the example |
| `cqueue_put_left`, `cqueue_get`, `cqueue_get_right`, `chsm_defer`, `chsm_recall`, `crf_step` | no: only where the main loop runs |

The queue is made for interrupts that put events in and a main loop that takes them out. `cqueue_put` reserves the place
first and writes the pointer after that. An interrupt always finishes both before the main loop goes on. A *thread* may
be stopped in between: with an RTOS, run `crf_step()` in a task whose priority is lower than that of every task that
posts, or lock around the call.

On Linux, macOS and MinGW, CRF uses the atomics of C11. Everywhere else, **a microcontroller above all, your program
supplies two functions** (`atomic_ops.h`), usually by switching the interrupts off for a moment. For a Cortex-M:

```c
bool atomic_compare_exchange_u16(atomic_uint16_t *obj, uint16_t *expected, uint16_t desired)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    bool same = *obj == *expected;
    if (same) *obj = desired; else *expected = *obj;
    __set_PRIMASK(mask);
    return same;
}

uint16_t atomic_fetch_add_u16(atomic_uint16_t *obj, uint16_t value)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    uint16_t old = *obj;
    *obj = old + value;
    __set_PRIMASK(mask);
    return old;
}
```

Define `CHSM_CFG_EXTERN_ATOMICS` to supply them on a PC too.

## Settings

Give these to the compiler, for example `-DCHSM_CFG_LITE`.

| Macro | Effect |
| --- | --- |
| `CHSM_CFG_LITE` | leaves out the pointers to functions in the structs; the macros call the functions directly |
| `CHSM_CFG_NO_FAULT_CNT` | leaves out `fault_cnt`, the count of events that a full queue lost |
| `CHSM_CFG_NO_DEBUG` | leaves out the log that the templates write with `debug_prefix` |
| `CHSM_CFG_EXTERN_ATOMICS` | the program supplies the two atomic functions, on a PC too |
| `SIGNAL_T` | the type of a signal; default `uint16_t` |

!!! warning
    The first two change the size of the structs. The library and **every** file that includes its headers need the same
    settings. In CMake: `target_compile_definitions(crf PUBLIC CHSM_CFG_LITE)`.

Bytes of RAM on a 32-bit Cortex-M (measured with `arm-none-eabi-gcc`):

| Struct | Default | `NO_FAULT_CNT` | `LITE` | both |
| --- | --- | --- | --- | --- |
| `cevent_tst` | 4 | 4 | 4 | 4 |
| `cqueue_tst` | 32 | 28 | 16 | 12 |
| `chsm_tst`, with its two queues | 76 | 68 | 44 | 36 |
| `cpool_tst` | 20 | 20 | 12 | 12 |
| `crf_tst` | 32 | 32 | 12 | 12 |

Add 4 bytes for every place in a queue, and the buffers of the pools.

## Events from values and bits

`cvalue` watches a number, such as a temperature, and sends an event when it goes below, into or above a range. The
new range must be seen `filter_count_u32` times in a row.

```c
static cvalue_tst temperature = {.config = {
    .low_limit_event_pst = &cold_st, .in_range_event_pst = &fine_st, .high_limit_event_pst = &hot_st,
    .low_limit_i32 = 10, .high_limit_i32 = 80, .filter_count_u32 = 3, .send = my_send }};

cvalue_init(&temperature);
temperature.set_value(&temperature, reading);   /* for every new reading */
```

`cbits` does the same for up to 32 bits, such as buttons or fault flags. Every bit that changes sends an event from
`active_events_pst` (it became 1) or `inactive_events_pst` (it became 0). The place in the array is the number of the
bit; a signal of 0 sends nothing.

```c
static cbits_tst buttons = {.config = {
    .active_events_pst = pressed_ast, .inactive_events_pst = released_ast, .send_pft = my_send }};

cbits_init(&buttons, 0);
buttons.set_data(&buttons, port);               /* for every new reading */
```

`my_send` has the form `void my_send(void *user_param_pv, const cevent_tst *e_pst)`.

- Give `cbits` both arrays, with the same bits in use: a bit that becomes 1 and has no active event sends its inactive one.
- The second parameter of `cbits_init` is not used. The bits before the first `set_data` are `prev_data_u32`, 0 here.

## Tests of the library

The unit tests are in `languages/c/c_rf/test`. How to build them is in
[C modules](c-modules.md#build-and-test).
