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

The other way, a line ``@lamp SWITCH`` is an event for the machine: pass what arrives to ``lamp_command()``.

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
   * - Debug session in VS Code (cortex-debug)
     - a program that you debug, see :ref:`debug_sessions`

The last one reads the variable while the processor runs (``read_memory`` on OpenOCD's Tcl port), so the chip has to allow
that, as Cortex-M does. Give it the ELF file and the name of the variable. It sees only what lasts longer than its
period, and no signals: of two transitions between the same states it cannot tell which one was taken, and counts
neither. With CRF the state is a pointer to a function: take 4 bytes and the offset of ``state_handler_pft``.

A host program can add sources: ``Service.sources`` in ``chsm/service.py``, classes derived from ``live.Source``.

Clicking on a transition
========================

In a simulation, a click on a transition takes it, whatever its guard says: on its line or its label in the drawing, or
on its row in the outline. What can be taken from the present state stands out. A click on an internal event sends it.

With a running system, switch on *A click on a transition sends its event to the system* first; it is off after each
connection, because it makes a real machine do something. The program then gets the event and asks its guards itself.
That needs a source that can write: a serial port, a socket, or a debug session, not OpenOCD's memory reads.

.. _debug_sessions:

Debug sessions: cortex-debug
============================

The extension in ``vscode-debug/`` shows the machine beside the code while you debug with `cortex-debug
<https://github.com/Marus/cortex-debug>`_; other debuggers work too. Run *CHSM: Follow a State Machine…*, choose the
drawing and name the variable, or write it into ``.vscode/settings.json``:

.. code-block:: json

   "chsm.debug.machines": [{ "drawing": "oven.html", "variable": "oven", "watch": ["oven.left"] }]

* **When the program stops**, after a step or at a breakpoint, the state is read and the drawing follows.
* **While it runs**, cortex-debug can read too, if ``launch.json`` has ``"liveWatch": {"enabled": true}`` and the GDB
  server takes a second client, as OpenOCD and J-Link do. Renode takes one. What lasts shorter than the period is missed.
* **Every event, with its signal**, comes from a program that reports its events (``-DOVEN_TRACE``) and a ``"trace":
  "localhost:3456"`` with the port of its text: an emulated UART of Renode, or OpenOCD's RTT server.

The time is that of the program: it stands still at a breakpoint. A click on a transition calls ``oven_dispatch()`` in the
paused program, or sends the line to the ``trace`` port while it runs. ``"state"`` and ``"dispatch"`` are the expressions
for machines that name things differently; for CRF take ``"state": "oven.super.state_handler_pft"`` as your struct has it.

How it counts
=============

Time in a state runs from one movement to the next, by the clock of the source. A movement whose event was handled
without leaving the state is no transition. Where an event with a guard leads back into its own state, an event that
the guard refused looks the same as one that it let pass.
