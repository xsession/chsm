.. _first_module:

=================================
Creating Your First Module
=================================

``chsm new`` makes a folder with a drawing, its code, a test and a CMake file. It has three kinds of module:

.. list-table::
   :widths: 40 60
   :header-rows: 1

   * - Command
     - Result
   * - ``chsm new lamp --kind simple``
     - a small machine in plain C, without a library
   * - ``chsm new lamp --kind crf``
     - the same machine on the CRF library (:ref:`crf_runtime`)
   * - ``chsm new my_sensor``
     - the draft of a driver for a sensor on I2C (:ref:`gui_new_module`)

A folder as the second word says where to make it; the default is the present one.

What You Get
============

::

   lamp/
   ├── .chsm/settings.json       where the code goes
   ├── CMakeLists.txt
   ├── doc/lamp.html             the drawing
   ├── inc/lamp.h
   ├── src/lamp.c                generated, never edit it
   ├── src/lamp_functions.c      written once, then yours
   └── test/main.c

With ``--kind crf`` there is also ``inc/lamp_functions.h`` (generated), and ``inc/lamp.h`` is yours: it holds the signals, the
events and the struct of the machine.

Build and Run the Test
======================

.. code-block:: bash

   cmake -B lamp/build -S lamp
   cmake --build lamp/build
   cd lamp/build && ctest

A CRF-based module has to know where the library is: add ``-DCRF_DIR=<chsm>/languages/c/c_rf`` to the first command.

Next Steps
===========

* Open the drawing: ``chsm lamp/doc/lamp.html``.
* Change it, then write the code again: **Run the jobs of the project** in the tab *Code*, or ``chsm run lamp/inc/lamp.h``.
* Write actions and guards in the drawing or in ``src/lamp_functions.c``.
