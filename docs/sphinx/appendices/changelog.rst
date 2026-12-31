.. _appendix_changelog:

==========================
Changelog
==========================

The version is still 1.0.0; the list is by date. The code is experimental, and files written by an older version may need to be
generated again.

December 2026
=============

* **One package.** The four copies of the generator became the Python package ``chsm``, with the command ``chsm``.
* **New editor.** The hierarchical drawing and the linear statechart of one machine, both editable; checks, simulation, code and a
  live view. It works on a phone too.
* **Ten languages**: C, C++, C#, Rust, Java, Python, TypeScript, JavaScript, Verilog and VHDL, each compared with the simulation.
* **Simple and CRF-based machines** in C, chosen for each drawing.
* **Saved tests** in the drawing, ``chsm test``, JUnit XML.
* **Live view** over a serial port, a socket or OpenOCD, with a heat map, and an extension for debug sessions in VS Code.
* **QModel** files (``.qmodel``) can be read and written, draw.io files written.
* **C modules**: CANopen with all SDO transfers, and one machine for 228 sensor chips.
* **New sensor driver**: the draft of ``chsm new NAME`` compiles and passes its unit test.
* **I2C master**: after ``SIG_I2C_RESET_SLAVE_COMM`` or ``SIG_I2C_RESET_PERIPH`` it serves the bus again; before, it stayed stuck. The two
  functions of the driver may be ``NULL``.
* **LM73**: temperatures below 0 °C and above 32.7 °C are right.

April 2026
==========

* ``CHSM_CFG_LITE``, ``CHSM_CFG_NO_FAULT_CNT`` and ``CHSM_CFG_NO_DEBUG`` for a smaller C library.
* A desktop program (``gui_react``).
