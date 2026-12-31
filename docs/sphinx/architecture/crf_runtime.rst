.. _crf_runtime:

===========================
CRF Runtime Library
===========================

The C Reactive Framework (CRF) provides a deterministic active-object
runtime for embedded targets.

Design Principles
==================

* **Run-to-completion (RTC):** Each event is fully processed before the
  next one is dequeued.  No preemption within a state machine step.
* **Static memory only:** All queues and pools are pre-allocated.
  No ``malloc`` at runtime.
* **ISR-safe event posting:** ``cqueue_put`` is wait-free (one atomic
  addition), so interrupts can post events.
* **Pre-calculated transitions:** The code generator computes exit/entry
  paths at generation time; the runtime does not walk the hierarchy.

Execution Model
================

.. mermaid::

   sequenceDiagram
     participant ISR as Interrupt / Thread
     participant Q as Event Queue
     participant CRF as crf_step()
     participant HSM as State Handler

     ISR->>Q: cqueue_put(event)
     loop Main loop
       CRF->>Q: cqueue_get()
       Q-->>CRF: event pointer
       CRF->>HSM: state_handler(self, event)
       HSM-->>CRF: returns
       CRF->>CRF: crf_gc(event) if no queue holds it
     end

The ``crf_step()`` function iterates over all registered HSMs, dequeues one
event per HSM and dispatches it to the current state handler.  After
dispatch, events with a reference count of zero are returned to their pool.

Struct Relationships
=====================

.. mermaid::

   classDiagram
     class crf_tst {
       +chsm_tst **chsm_ap
       +cpool_tst *pool_ast
       +uint16_t pool_cnt_u16
       +crf_step() bool
       +crf_new_event() void*
       +crf_gc() void
     }
     class chsm_tst {
       +cqueue_tst event_q_st
       +cqueue_tst defer_q_st
       +state_handler_pft
       +send()
       +next : chsm_tst*
     }
     class cqueue_tst {
       +cevent_tst **events
       +uint16_t max
       +atomic head, tail
       +put() / get()
     }
     class cpool_tst {
       +uint8_t *pool
       +uint16_t esize, ecnt
       +atomic head
       +new() / gc()
     }
     class cevent_tst {
       +signal_t sig
       +gc_info_tst gc_info
     }
     crf_tst --> chsm_tst : manages
     crf_tst --> cpool_tst : owns
     chsm_tst --> cqueue_tst : embeds 2×
     cpool_tst --> cevent_tst : allocates
     cqueue_tst --> cevent_tst : stores pointers

Thread Safety
==============

.. list-table::
   :widths: 30 20 50
   :header-rows: 1

   * - Function
     - Safety
     - Notes
   * - ``cqueue_put``
     - ISR-safe
     - Atomic addition on ``head``; several interrupts may post.
   * - ``cqueue_get``
     - Main-thread only
     - Single consumer assumed.
   * - ``cpool_new``
     - ISR-safe
     - CAS-based free-list pop.
   * - ``cpool_gc``
     - ISR-safe
     - CAS-based free-list push. If an interrupt gives events back, take
       events of that pool only in interrupts.
   * - ``crf_step``
     - Main-thread only
     - Iterates HSMs sequentially.
   * - ``cqueue_put_left``, ``cqueue_get_right``, ``chsm_defer``, ``chsm_recall``
     - Main-thread only
     - They change ``tail`` or ``head`` without an atomic operation.

``cqueue_put`` reserves a place and then writes the pointer. An interrupt always finishes both before the main loop goes on; a
thread may be stopped in between. With an RTOS, run ``crf_step()`` at a lower priority than every task that posts, or lock.

Atomic Operations
=================

On Linux, macOS and MinGW the library uses the atomics of C11. On every other target, a microcontroller above all, the program
supplies ``atomic_compare_exchange_u16()`` and ``atomic_fetch_add_u16()`` (``atomic_ops.h``), usually by switching the interrupts off
for a moment. ``CHSM_CFG_EXTERN_ATOMICS`` asks for them on a PC too.
