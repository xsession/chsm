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
     - ``.c``, ``_functions.h``
     - the functions; runs on the CRF library (events with data, queues, pools)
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

Bodies in C that the drawing has for its functions are used in C and C++; the other languages carry them as a comment.
In hardware all that belongs to one event happens in one clock: the order of the functions is lost, and all guards are
read before any of them acts.

.. code-block:: bash

   chsm generate doc/lamp.html -t rust -o src/

A project with templates or paths of its own uses jobs: :ref:`config_project_settings`.
