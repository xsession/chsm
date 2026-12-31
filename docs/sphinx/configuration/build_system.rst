.. _config_build_system:

==============================
CMake Build System
==============================

The C library and its modules are one CMake project in ``languages/c``. It needs CMake 3.19 or newer and the submodules
``languages/c/cmake_utils`` and, for the tests, ``languages/c/unity``.

Project Layout
===============

.. code-block:: text

   languages/c/
   ├── CMakeLists.txt            top-level project
   ├── cmake_utils/              CMake functions, files for cross compilers (submodule)
   ├── c_rf/                     CRF library
   ├── modules/
   │   ├── interfaces/           events between the modules and the hardware
   │   ├── protocols/            i2c_master, spi_master, canopen
   │   ├── devices/              drivers, by kind: temperature/lm73, memory/fram, ...
   │   └── signal_classes_modules/
   ├── scripts/                  batch files for Windows
   └── unity/                    Unity test framework (submodule)

Functions
=========

``add_module_lib``
-------------------

.. code-block:: cmake

   add_module_lib(
       NAME      lm73
       PACKAGE   chsm
       SOURCE    src/lm73.c src/lm73_functions.c
       INCLUDE   inc
       LINK      chsm::i2c_master signal_classes_modules
       DEFINES   NDEBUG
       STANDARD  11
   )

Makes the static library ``lm73`` with the other name ``chsm::lm73``. When tests are on, it adds the folder ``test`` as well.

``add_module_test``
--------------------

.. code-block:: cmake

   add_module_test(
       NAME      lm73_test
       SOURCE    tsrc/main.c tsrc/ut_lm73_test.c
       LINK      unity lm73
       DEFINES   CHSM_BUILD_TESTS
       STANDARD  11
   )

Makes a program and registers it with ``ctest``. Both functions are in ``cmake_utils/utils/add_targets.cmake``.

Build Commands
===============

From the root of the repository:

.. code-block:: bash

   cmake -B build -S languages/c -DCHSM_BUILD_TESTS=ON
   cmake --build build
   ctest --test-dir build --output-on-failure

Only one test: ``cmake --build build -t lm73_test``, then ``ctest --test-dir build -V -R lm73_test``.

Not every driver is part of the build: ``modules/devices/CMakeLists.txt`` says which are.

Cross-Compilation
==================

Pass one of the files in ``cmake_utils/compilers``:

.. code-block:: bash

   cmake -B build-stm32 -S languages/c \
       -DCMAKE_TOOLCHAIN_FILE=cmake_utils/compilers/toolchain-stm32l4.cmake

The others are for MinGW, XC16 and the TI compilers (ARM, C28x, F2806x).

Adding a New Module
====================

See :ref:`gui_new_module`. Every folder of ``modules`` has a ``CMakeLists.txt`` that names its parts with ``add_subdirectory``.
