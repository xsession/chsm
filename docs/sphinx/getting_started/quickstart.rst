.. _quickstart:

===========
Quick Start
===========

A machine with two states, from the drawing to its C code.

Step 1 — Start the Editor
=========================

.. code-block:: bash

   chsm

The browser shows an empty drawing.

Step 2 — Draw the States
========================

* **Add a state:** press ``s`` where the mouse is, or use *+ State* of the linear view. Make ``off`` and ``on``.
* **Rename a state:** select it and write its name in the panel, or press ``F2`` in the linear view.
* **Say where it begins:** select ``off`` and press **Begin here** in the panel. By hand: ``i`` for the initial state, ``t`` for its
  transition.

Step 3 — Add Transitions
========================

1. Press ``t`` and click the border of the first state; each click on the paper is a corner.
2. Click the border of the other state.
3. Select the transition and write its label:

   ::

      SIGNAL [guard()]/ action()

   Examples: ``SWITCH/ lamp_on()``, ``TICK [is_over()]/ lamp_off()``.

Step 4 — Check and Simulate
===========================

The tab **Check** lists what is wrong. In the tab **Simulate**, press **Start** and send events.

Step 5 — Generate Code
======================

**Save** the drawing as ``lamp.html``. In the tab **Code**, choose *C* and **Simple**, and press **Write the files**. The same on the
command line:

.. code-block:: bash

   chsm generate lamp.html -t c

``lamp.h`` and ``lamp.c`` are written anew every time; ``lamp_functions.c`` is written once and then yours.

Step 6 — Use It
===============

.. code-block:: c

   #include "lamp.h"

   static lamp_t lamp;

   int main(void)
   {
       lamp_init(&lamp);                    /* takes the initial transition */
       lamp_dispatch(&lamp, LAMP_SWITCH);   /* handles one event to its end */
       return 0;
   }

For a machine with a queue, choose **CRF-based** instead; :ref:`memory_management` shows its main program.
