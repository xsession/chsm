.. _config_project_settings:

==============================
Project Settings
==============================

``.chsm/settings.json`` in the folder of a file, or in one above it, says what code is made for it. Each key is the name
of a file, usually the header of the machine. Paths are relative to that file.

.. code-block:: json

   {
       "lamp.h": {
           "drawing": "../doc/lamp.html",
           "jobs": [
               {
                   "title": "C code",
                   "output": "../src/lamp.c",
                   "template": "chsm_c_template.jinja",
                   "template_params": {"top_func": "lamp_top"}
               }
           ]
       }
   }

``chsm run inc/lamp.h`` or the editor's tab *Code* runs the jobs.

.. list-table::
   :widths: 20 80
   :header-rows: 1

   * - Key
     - Meaning
   * - ``output``
     - the file to write
   * - ``template``
     - one of ``chsm/templates``, or a file in the ``.chsm`` folder
   * - ``template_params``
     - whatever the template uses, as ``data.template_params``
   * - ``target``
     - instead of ``template``: a built-in target (``c``, ``crf``, ``cpp``...) with all its files; ``output`` is then a folder, and
       ``headers`` one for the headers. Files that are yours are written once
   * - ``insert``
     - ``{"start_mark": ..., "end_mark": ...}``: write only between these two lines of an existing file
   * - ``once``
     - write only if the file is not there yet
   * - ``language``
     - gives the template ``data.machine``, the machine written for one of the languages of ``chsm/languages.py``
   * - ``raw_data``, ``dump_ir``
     - ``data.raw_data``: the drawing itself; a ``.json`` with all that the template gets beside the drawing

``debug_prefix`` among the parameters of the CRF templates adds a call of ``<prefix>_debug_log_func`` to every handled
signal, unless ``CHSM_CFG_NO_DEBUG`` is defined.

The tutorial (``docs/tutorial``) writes a template from the start.
