
Installing for CHSM
====================

Of the GUI and code generation
-------------------------------

#. Any current browser.
#. Python 3.10+
#. You can install the packages like this:

.. code-block:: bash

   pip3 install -e .

Of the C unit tests
--------------------
The C code uses the Unity unit testing framework for running the tests. Unity and
the CMake functions are submodules:

.. code-block:: bash

   git submodule update --init languages/c/cmake_utils languages/c/unity
   cmake -B build -S languages/c -DCHSM_BUILD_TESTS=ON
   cmake --build build
   ctest --test-dir build
