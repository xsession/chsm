.. _appendix_faq:

==========================
FAQ
==========================

General
========

**What is CHSM?**
   CHSM (C Hierarchical State Machine) is a visual editor and code
   generation framework for designing UML-style hierarchical state
   machines and generating runtime code for embedded systems.

**Which languages are supported?**
   C, C++, C#, Rust, Java, Python, TypeScript, JavaScript, Verilog and VHDL.

**Is the generated C code suitable for safety-critical systems?**
   The runtime uses no ``malloc`` and no recursion.  It can serve as a foundation
   for safety-relevant code, but formal qualification (e.g. DO-178C,
   IEC 61508) requires additional verification steps.

Runtime
========

**How deep can states be nested?**
   As deep as you like.  The generator flattens the machine, so nesting costs
   nothing at run time.  ``CHSM_MAX_NESTING_LEVEL`` in ``chsm.h`` has no effect.

**What happens when a queue overflows?**
   ``cqueue_put`` returns ``-1`` and increments ``fault_cnt`` (unless
   disabled).  The event is lost.  ``CRF_POST`` has no return value, so call
   ``cqueue_put`` where you must know.

**Can I use CHSM with an RTOS?**
   Yes.  Call ``crf_step()`` from a dedicated task.  Queue put
   operations are ISR-safe.  That task needs a lower priority than every task
   that posts events, or a lock around ``cqueue_put`` (see :ref:`crf_runtime`).

**How do I reduce RAM usage?**
   Enable ``CHSM_CFG_LITE``, ``CHSM_CFG_NO_FAULT_CNT``, and
   ``CHSM_CFG_NO_DEBUG``.  See :ref:`config_runtime_tuning`.

Code Generation
================

**Can I regenerate code without losing my function implementations?**
   Yes.  ``<module>_functions.c`` is written once and then never again, and so
   is ``<module>.h`` of a CRF-based machine.  When the drawing has a function
   that your file lacks, CHSM says so.  The bodies can also be kept in the
   drawing.

**How do I add a new target language?**
   1. Write a Jinja template in ``chsm/templates/``.
   2. Add the language to ``LANGUAGES`` in ``chsm/languages.py`` (types, words that cannot be names).
   3. Add a target to ``TARGETS`` in ``chsm/project.py``; the editor and the command line list it.
   4. Add it to ``tests/test_languages.py``, which compares it with the simulation.

GUI
====

**The editor window doesn't open.**
   ``chsm`` prints the address of the editor; open it in any current browser.

**Can I run it without the editor, on a build server?**
   Yes, the command line does everything but drawing:

   .. code-block:: bash

      chsm generate lamp.html -t rust -o src/
      chsm run inc/lamp.h        # the jobs of .chsm/settings.json
      chsm check doc/*.html
      chsm test doc/*.html --junit out/chsm.xml
