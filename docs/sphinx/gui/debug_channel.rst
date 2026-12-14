.. _debug_channel:

==============================
Live: a running system
==============================

The tab **Live** follows a machine that runs somewhere else, on a board or in an emulator. Both views show

* the state it is in, with those around it;
* each transition that it takes, as a dot that moves along it;
* the **heat**: how much of the time it spends in each state and how often it takes each transition, either *recent*
  (the last seconds or minutes) or on *average* since it was connected.

The tab lists time, visits and mean stay of every state. A simulation shows the same movement and heat.

What the program reports
========================

One line of text for each event, through whatever carries text; other output between the lines does no harm:

.. code-block:: text

   @lamp off SWITCH on
   @lamp - - off

These are the machine, the state before, the signal and the state after. ``-`` stands for what is not known, or for the
beginning. A fifth word is the time in seconds, for a system that knows it better than the receiving PC.

The plain C of CHSM does this when it is compiled with ``-DLAMP_TRACE`` (the name of the machine). ``lamp_trace()`` in
``lamp_functions.c`` is yours: it prints the line, and can send it any other way. Without the define nothing is added.

In C++ and the other languages, report around ``dispatch``:

.. code-block:: cpp

   auto from = lamp.state();
   lamp.dispatch(signal);
   printf("@lamp %s - %s\n", Lamp::name(from), Lamp::name(lamp.state()));

The log of the CRF templates with ``debug_prefix`` is understood too, and JSON lines like
``{"type": "state", "active": ["off"]}`` and ``{"type": "variables", "vars": {"count": 3}}``.

Where it comes from
===================

.. list-table::
   :widths: 30 70
   :header-rows: 1

   * - Source
     - For
   * - Serial port
     - a board; needs ``pip install pyserial``
   * - Serial port over the network, emulated UART
     - Renode's socket terminal, ``ser2net``, the RTT server of OpenOCD
   * - A program connects to this port
     - programs on a PC; they connect to port 9999
   * - State variable, read by OpenOCD
     - a board whose program reports nothing

The last one reads the variable while the processor runs (``read_memory`` on OpenOCD's Tcl port), so the chip has to allow
that, as Cortex-M does. Give it the ELF file and the name of the variable. It sees only what lasts longer than its
period, and no signals: of two transitions between the same states it cannot tell which one was taken, and counts
neither. With CRF the state is a pointer to a function: take 4 bytes and the offset of ``state_handler_pft``.

A host program can add sources: ``Service.sources`` in ``chsm/service.py``, classes derived from ``live.Source``.

How it counts
=============

Time in a state runs from one movement to the next, by the clock of the source. A movement whose event was handled
without leaving the state is no transition. Where an event with a guard leads back into its own state, an event that
the guard refused looks the same as one that it let pass.
