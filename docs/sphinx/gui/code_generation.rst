.. _gui_code_generation:

==========================
Code Generation
==========================

The hierarchy is gone before any template is rendered: ``chsm/hsm`` makes a table of what each signal does in each leaf state, with
the exit, entry and init functions on the way. Every language writes the same table, so all of them behave alike;
``tests/test_languages.py`` builds and runs random machines in each and compares them with the simulation.

.. list-table::
   :widths: 14 26 60
   :header-rows: 1

   * - Target
     - Files
     - Your part
   * - ``c``
     - ``.h``, ``.c``, ``_functions.c``
     - ``_functions.c`` is written once and then yours; no library needed
   * - ``crf``
     - ``.h``, ``.c``, ``_functions.h``, ``_functions.c``
     - ``.h`` (signals, events, object) and ``_functions.c`` are written once and then yours; runs on the CRF library
   * - ``cpp``
     - ``.hpp``, ``.cpp``
     - derive from the class, override its functions
   * - ``csharp``, ``java``
     - ``.cs``, ``.java``
     - the same
   * - ``python``, ``javascript``, ``typescript``
     - ``.py``, ``.mjs``, ``.ts``
     - the same
   * - ``rust``
     - ``.rs``
     - implement the trait ``Actions``
   * - ``verilog``, ``vhdl``
     - ``.v``, ``.vhd``
     - guards are inputs, functions are outputs that are high for one clock
   * - ``drawio``, ``qmodel``
     - ``.drawio``, ``.qmodel``
     - other editors: draw.io, and QM / QP

Simple or CRF-based
===================

The drawing says which kind of machine it is in C: **Simple** or **CRF-based** in the tab *Code*. It is saved with the drawing, and
``chsm generate`` without ``-t`` follows it. A drawing that does not say it is CRF-based when its jobs use the CRF templates or it
calls ``chsm_defer()`` or ``chsm_recall()``, else simple.

* **Simple**: ``lamp_dispatch(&lamp, LAMP_SWITCH)`` handles one event to its end. No library, no queue, no memory but the struct.
  For one machine that is called from one place.
* **CRF-based**: an active object of :ref:`crf_runtime`. Events wait in its queue, may carry data and may come from interrupts;
  ``chsm_defer()`` and ``chsm_recall()`` keep them for later.

Variables and C bodies are written the same way for both: ``self`` is the machine. In a CRF-based one a body also has the event,
``e_pst``. A function that chooses a state returns ``LAMP_STATE_ON`` in both.

When the drawing has a signal or function that a file of yours lacks, writing the files says so and leaves your file alone.

Bodies in C that the drawing has for its functions are used in C and C++; the other languages carry them as a comment.
In hardware all that belongs to one event happens in one clock: the order of the functions is lost, and all guards are
read before any of them acts.

.. code-block:: bash

   chsm generate doc/lamp.html -t rust -o src/

A project with templates or paths of its own uses jobs: :ref:`config_project_settings`.
