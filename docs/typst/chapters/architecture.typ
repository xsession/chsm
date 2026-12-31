= Architecture

== Layer Model

The CHSM system is organised into three layers. Each layer communicates strictly downward — the runtime has no dependency on the GUI.

#table(
  columns: (1fr, 3fr),
  table.header([*Layer*], [*Responsibility*]),
  [GUI Editor], [Editing, checks, simulation and tests of a machine; live view. The drawing is an HTML file with the model as JSON inside.],
  [Code Generator], [Reads the drawing, flattens the machine and writes the files with one Jinja template per language.],
  [CRF Runtime], [Run-to-completion event loop, static memory pools, event queues, freeing of events.],
)

== Execution Model

The CRF runtime uses a *run-to-completion* (RTC) execution model:

+ `crf_step()` iterates over all registered state machines.
+ For each HSM, it dequeues one event from the event queue.
+ Taking it out decrements its reference count.
+ The current state handler is called with it. The handler calls the actions of the transition, with all exit and entry actions, and sets the new state. The generator worked them out beforehand; the library knows nothing of nested states.
+ If the reference count is zero, `crf_gc()` returns the event to its pool.

A handler always ends before the next event of the program is handled. Interrupts may post events meanwhile.

== Struct Relationships

The core data structures form a clear ownership hierarchy:

- *`crf_tst`* owns the array of state machines and memory pools.
- *`chsm_tst`* embeds two `cqueue_tst` instances (event queue and defer queue).
- *`cpool_tst`* manages a contiguous buffer of fixed-size event blocks.
- *`cevent_tst`* is the base event type with signal and GC metadata.
- All derived events embed `cevent_tst` as their first member.

== Thread Safety Model

#table(
  columns: (1fr, 1fr, 2fr),
  table.header([*Operation*], [*Safety*], [*Notes*]),
  [`cqueue_put`], [ISR-safe], [Atomic addition on `head`; several interrupts may post.],
  [`cqueue_get`, `cqueue_put_left`, `cqueue_get_right`], [Main only], [Single consumer assumed.],
  [`cpool_new`], [ISR-safe], [CAS-based free-list pop.],
  [`cpool_gc`], [ISR-safe], [CAS-based free-list push. If an interrupt gives events back, take events of that pool only in interrupts.],
  [`crf_step`], [Main only], [Iterates HSMs sequentially in a single thread.],
)

With an RTOS, run `crf_step` at a lower priority than every task that posts, or lock around the call. On a microcontroller the program supplies the two functions of `atomic_ops.h`.

== Directory Layout

```
chsm/
├── chsm/                   # Editor, checks, simulation, code generators
│   ├── templates/          # One Jinja template per language
│   ├── module_starter/     # What `chsm new --kind simple | crf` starts from
│   ├── module_template/    # What `chsm new` starts from for a sensor
│   └── web/                # The page of the editor
├── tests/                  # Tests of the package
├── languages/
│   └── c/                  # C runtime + modules
│       ├── c_rf/           # CRF library (cevent, cqueue, cpool, crf)
│       ├── modules/        # Bus masters, CANopen, device drivers
│       ├── cmake_utils/    # CMake functions
│       └── unity/          # Unity test framework
└── docs/
    ├── sphinx/             # Sphinx documentation (HTML/PDF)
    └── typst/              # Typst documentation (PDF)
```
