= Introduction

== What is CHSM?

CHSM (C Hierarchical State Machine) is an integrated toolchain for designing, generating, and executing UML-style hierarchical state machines on embedded targets.

The project consists of three layers:

+ *Visual Editor* — A page in the browser that shows one machine as a drawing and as a linear statechart, checks and simulates it.
+ *Code Generator* — Jinja templates that write C, C++, C\#, Rust, Java, Python, TypeScript, JavaScript, Verilog and VHDL.
+ *CRF Runtime Library* — A small C library without `malloc`: event queues that interrupts can fill, memory pools and the loop that runs the machines. Simple machines do not need it.

== Key Features

#table(
  columns: (1fr, 2fr),
  table.header([*Feature*], [*Description*]),
  [Visual Editor], [Drawing and outline of one machine, both editable; checks, simulation, saved tests.],
  [Multi-Language], [Ten languages from one drawing, each tested against the simulation.],
  [Zero Malloc], [All queues and pools are statically pre-allocated — no `malloc` at runtime.],
  [ISR-Safe], [Event posting uses an atomic addition; safe to call from interrupts.],
  [Configurable], [Three flags (`CHSM_CFG_LITE`, `NO_FAULT_CNT`, `NO_DEBUG`) trade features for smaller footprint.],
  [Live View], [Follows a running system over a serial port, a socket or OpenOCD, with a heat map.],
  [New Modules], [`chsm new` makes a module with drawing, code and test.],
)

== Document Scope

This reference manual covers:

- System architecture and design principles.
- Complete C API reference for all runtime structs, functions, and macros.
- Code generation pipeline and template customisation.
- Build system and runtime configuration options.

For quick-start tutorials, see the HTML documentation built with Sphinx.
