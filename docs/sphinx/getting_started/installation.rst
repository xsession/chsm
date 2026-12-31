.. _installation:

============
Installation
============

Prerequisites
=============

.. list-table::
   :widths: 30 70
   :header-rows: 1

   * - Component
     - Requirement
   * - Python
     - 3.10 or later
   * - Browser
     - any current one
   * - C compiler
     - C99 or later; only to build the generated C
   * - CMake
     - 3.13 for a module of ``chsm new``, 3.19 for the C library and its modules

Install the Editor and the Code Generators
==========================================

.. code-block:: bash

   git clone https://github.com/xsession/chsm.git
   cd chsm
   pip install -e .
   chsm

The editor opens in your browser at ``http://127.0.0.1:<port>/``. Without installing, ``python -m chsm`` does the same in this folder
if Jinja2 is there. For the live view over a serial port: ``pip install -e ".[serial]"``.

Build the C Tests
=================

They need two submodules: the CMake functions and the `Unity <https://github.com/ThrowTheSwitch/Unity>`_ test framework.

.. code-block:: bash

   git submodule update --init languages/c/cmake_utils languages/c/unity
   cmake -B build -S languages/c -DCHSM_BUILD_TESTS=ON
   cmake --build build
   ctest --test-dir build --output-on-failure

Optional: This Documentation
============================

.. code-block:: bash

   pip install -r docs/requirements.txt
   cd docs/sphinx
   make html          # in _build/html/

The reference manual as a PDF, with `Typst <https://github.com/typst/typst/releases>`_:

.. code-block:: bash

   cd docs/typst
   typst compile main.typ
