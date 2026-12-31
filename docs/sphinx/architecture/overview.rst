.. _architecture_overview:

======================
Architecture Overview
======================

CHSM is organised into three layers that can be used independently.

.. mermaid::

   graph TD
     A[GUI Editor<br/>Python + JS] --> B[Code Generator<br/>flat machine → ten languages]
     B --> C[CRF Runtime<br/>C library]
     C --> D[Target Hardware<br/>ARM Cortex-M / POSIX]

Layers
======

GUI Editor
----------

A page (``chsm/web``, vanilla JavaScript and SVG) and a small web server of the Python standard library
(``chsm/server.py``). State machines are stored as JSON inside of self-contained HTML files, so that any browser
shows them without the editor. The page shows a machine twice: as a hierarchical drawing and as a linear statechart.

``chsm/service.py`` is everything the page asks for as one function call, ``Service.call(name, data)``. A host program can
serve it under an address of its own instead of ``server.py``.

Package
-------

.. list-table::
   :widths: 25 75
   :header-rows: 1

   * - Module
     - Task
   * - ``drawing``
     - reads, writes and draws the files
   * - ``hsm``
     - the parser of the labels, and the flattened machine: for every leaf state, what each signal does
   * - ``project``, ``languages``
     - code from the flattened machine, through one Jinja template per language
   * - ``check``, ``simulate``
     - what is wrong with a machine; runs it in the order of the generated code
   * - ``edit``, ``layout``
     - the edits of the linear view; places states and routes transitions
   * - ``qmodel``, ``convert``
     - QModel-1 (``.qmodel``) to a drawing and back
   * - ``sequences``, ``cexpr``
     - the saved tests; the C of a drawing, run without a compiler
   * - ``newmodule``
     - ``chsm new``
   * - ``live``
     - what a running machine reports: serial port, socket, memory

CRF Runtime Library
-------------------

A self-contained C library at ``languages/c/c_rf/``: C99, with the atomics of C11 where the compiler has them.

.. list-table::
   :widths: 20 80
   :header-rows: 1

   * - File
     - Purpose
   * - ``chsm.c / .h``
     - Hierarchical state machine core (ctor, init, dispatch, defer, recall)
   * - ``cevent.h``
     - 4-byte base event (signal + GC bit-field)
   * - ``cqueue.c / .h``
     - Wait-free MPSC event queue (atomic head/tail)
   * - ``cpool.c / .h``
     - Lock-free O(1) memory pool (CAS-based allocation)
   * - ``crf.c / .h``
     - Active object framework (new, post, step, gc)
   * - ``cvalue.c / .h``, ``cbits.c / .h``
     - Events from a number or from bits
   * - ``atomic_ops.h``
     - The two atomic functions
   * - ``chsm_cfg.h``
     - Compile-time footprint configuration

Directory Layout
=================

::

   chsm/
   ├── chsm/                   Editor, checks, simulation, code generators
   │   ├── templates/          One Jinja template per language
   │   ├── module_starter/     What ``chsm new --kind simple | crf`` starts from
   │   ├── module_template/    What ``chsm new`` starts from for a sensor
   │   └── web/                The page of the editor
   ├── gui_react/              The desktop program
   ├── vscode-debug/           The extension for debug sessions
   ├── tests/                  Tests of the package
   ├── languages/
   │   └── c/
   │       ├── c_rf/           CRF runtime library
   │       ├── cmake_utils/    CMake functions (submodule)
   │       ├── modules/        Protocol & device driver modules
   │       └── unity/          Unity test framework (submodule)
   └── docs/                   This documentation
