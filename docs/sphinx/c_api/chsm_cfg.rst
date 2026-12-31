.. _api_chsm_cfg:

=======================================
``chsm_cfg`` — Build Configuration
=======================================

.. contents:: On this page
   :local:
   :depth: 2

Header
======

.. code-block:: c

   #include <chsm_cfg.h>

Give the macros to the compiler (``-DCHSM_CFG_LITE``), or remove the comment marks in this file.  ``CHSM_CFG_LITE`` and
``CHSM_CFG_NO_FAULT_CNT`` change the size of the structs: **the library and every file that includes its headers need the same
settings.**

Configuration Macros
=====================

``CHSM_CFG_LITE``
-------------------

Strip virtual-dispatch function pointers from ``cqueue_tst``,
``cpool_tst``, and ``crf_tst``.  All calls become direct function
invocations, enabling the compiler to inline them.

**Impact:**

* Removes 4 function pointers from ``cqueue_tst`` (−16 B per queue on 32-bit).
* Removes 2 function pointers from ``cpool_tst`` (−8 B per pool).
* Removes 5 function pointers from ``crf_tst`` (−20 B per framework).
* Enables inlining of hot-path queue and pool operations.

``CHSM_CFG_NO_FAULT_CNT``
---------------------------

Remove the ``fault_cnt`` field from ``cqueue_tst``.

**Impact:**

* Saves 4 bytes per queue instance (2 queues per HSM → −8 B / HSM).
* Queue overflow is still reported via the ``-1`` return code; the
  counter is simply unavailable for diagnostics.

``CHSM_CFG_NO_DEBUG``
-----------------------

Leave out the log that the CRF templates write when a job has the parameter ``debug_prefix``: the function
``<prefix>_debug_log_func`` and its buffer ``<prefix>_debug_state_ac`` of 20 bytes.  Without ``debug_prefix`` it has no effect.

``CHSM_CFG_EXTERN_ATOMICS``
----------------------------

The program supplies the two functions of ``atomic_ops.h`` on a PC too.  On a microcontroller it always does.

RAM
===

Bytes on a 32-bit Cortex-M, measured with ``arm-none-eabi-gcc``:

.. list-table::
   :widths: 40 15 15 15 15
   :header-rows: 1

   * - Configuration
     - ``cqueue_tst``
     - ``chsm_tst``
     - ``cpool_tst``
     - ``crf_tst``
   * - Default
     - 32
     - 76
     - 20
     - 32
   * - ``CHSM_CFG_NO_FAULT_CNT``
     - 28
     - 68
     - 20
     - 32
   * - ``CHSM_CFG_LITE``
     - 16
     - 44
     - 12
     - 12
   * - both
     - 12
     - 36
     - 12
     - 12

``chsm_tst`` contains its two queues.  With one machine and one pool, both settings together save 68 bytes.

Recommended Profiles
=====================

.. list-table::
   :widths: 20 40 40
   :header-rows: 1

   * - Profile
     - Flags
     - Use Case
   * - Development
     - *(none)*
     - Full diagnostics, debug logging, fault counters.
   * - Release
     - ``CHSM_CFG_LITE``
     - Reduced RAM, keep overflow diagnostics.
   * - Minimal
     - ``LITE + NO_FAULT_CNT + NO_DEBUG``
     - Smallest footprint for constrained MCUs (e.g. Cortex-M0 with ≤8 KB RAM).

CMake Integration
==================

.. code-block:: cmake

   target_compile_definitions(crf PUBLIC
       CHSM_CFG_LITE
       CHSM_CFG_NO_FAULT_CNT
       CHSM_CFG_NO_DEBUG
   )

``PUBLIC`` passes them on to everything that links the library.
