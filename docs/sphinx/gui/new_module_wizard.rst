.. _gui_new_module:

===========================
A New Sensor Driver
===========================

``chsm new NAME`` without ``--kind`` makes the draft of a CRF module for a sensor on I2C. It is made on the command line; the editor
has no form for it. The two small kinds, ``simple`` and ``crf``, are in :ref:`first_module`.

.. code-block:: bash

   cd languages/c/modules/devices
   chsm new my_sensor

.. code-block:: text

   my_sensor/
   ├── .chsm/settings.json
   ├── CMakeLists.txt
   ├── doc/my_sensor.html
   ├── inc/
   │   ├── my_sensor.h
   │   ├── my_sensor_functions.h
   │   └── my_sensor_regs.h
   ├── src/
   │   ├── my_sensor.c
   │   └── my_sensor_functions.c
   └── test/
       ├── CMakeLists.txt
       └── tsrc/
           ├── main.c
           └── ut_my_sensor_test.c

What Is Left to Do
==================

The draft is the driver of the LM73 temperature sensor with another name. Add ``add_subdirectory(my_sensor)`` to
``devices/CMakeLists.txt``, and it builds and passes its unit test (``my_sensor_test``). Then, for your chip:

1. Change the registers and the address in ``inc/my_sensor_regs.h``, and ``MY_SENSOR_ID_REG_VALUE`` in ``inc/my_sensor.h``.
2. Add ``SIG_CLASS_MY_SENSOR`` to ``signal_classes_modules/inc/signal_classes_modules.h`` and write it as ``MY_SENSOR_SIG_CLASS`` in
   ``inc/my_sensor.h``. Until then every draft has class 600, so two of them must not be in one program.
3. Change the drawing and generate the code: ``chsm run my_sensor/inc/my_sensor.h``.
4. Adapt ``src/my_sensor_functions.c`` and the unit test.

Fields of the Template
======================

The request ``new_module`` of the HTTP API can also fill in fields of the template (``chsm/module_template/cookiecutter.json``). The
command line uses the defaults. ``comm_periph`` chooses the library in ``CMakeLists.txt``: ``i2c`` (the default), ``spi``, ``can`` or
anything else for none.
