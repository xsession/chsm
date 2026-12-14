.. _gui_editor:

=========================
Editor
=========================

.. code-block:: bash

   pip install -e .
   chsm doc/lamp.html

The editor opens in the browser. It shows the same machine in two ways, side by side or one at a time; what is selected,
edited or running in one is so in the other. On a narrow screen the panel lies over the views, on a phone they are
chosen at the bottom.

Drawing
=======

States are boxes inside of each other. ``s`` puts a state where the mouse is, ``i`` an initial state, ``t`` draws a
transition from border to border: every click is a corner, ``Space`` turns the corner, ``Backspace`` takes one back.
A state lies inside of the one that its upper left corner is in. ``d`` deletes. Drag the paper to move it,
``Ctrl`` and the wheel zoom, ``f`` shows all.

Linear
======

The `linear statechart notation <https://www.state-machine.com/linear-statechart-notation/>`_ of Quantum Leaps: an
outline with one row for a state, an action or an event, and the transitions as links at the right.

* ``F2`` writes in the row, ``s`` adds a state after it, ``Shift+S`` one inside, ``t`` a transition, ``e`` an event that is
  handled inside, ``c`` another branch for the same event with a guard.
* Drag an arrow to another state. Where there is none, the event becomes internal; the small square of an internal event
  can be dragged to a state as well.
* ``Tab`` moves a state into the one before it, ``Shift+Tab`` out of its state, ``Alt`` and the arrows move rows.

Edits here keep the drawing in order: what was drawn by hand stays where it is, its surroundings make room.

Labels
======

.. code-block:: text

   SIGNAL [guard()]/ action()
   SIGNAL [guard(LIMIT)]/ {first(); second(3)}
   [guard()]/ action()

A state's text has the same lines, and ``entry/``, ``exit/`` and ``init/``. A label without a signal is tried after every
event. A state whose name is a call, like ``s_history()``, stands for the state that this function returns.

Panel
=====

* **Edit**: the selected state or transition; functions, what they do in C and what they are for; the machine's variables.
* **Check**: what is wrong, with a way to it.
* **Simulate**: send events, answer guards, see states, variables and calls. Functions with C run it.
* **Code**: the files in ten languages; write them, or run the jobs of the project.
* **Live**: follows a real or emulated system, with a heat map (:ref:`debug_channel`).
