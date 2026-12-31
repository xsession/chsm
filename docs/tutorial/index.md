# Tutorial: write your own code template

!!! note
    This tutorial is for people who want CHSM to write code in a language or a style that it does not have yet.
    To learn the tool itself, start with [Getting started](../getting-started.md). The chapters call
    CHSM by its older name, *Cgen*, and their pictures show the older editor. Where they say *generate the code*, open
    the tab *Code* and press **Run the jobs of the project**, or use `chsm run`
    (see [Jobs](../reference.md#jobs-chsmsettingsjson)).

Cgen is a straightforward state machine design GUI with language-independent code generation capabilities. Output files are created using Jinja2 templates, allowing users to define custom templates to support any programming language or specific state machine implementation.

The following documentation outlines the development process for creating such a custom template.

[Chapter 1 - Anatomy of a state machine](ch1_anatomy_of_a_state_machine/sm.md)

[Chapter 2 - Minimal python code generator](ch2_minimal_python_codegen/minimal_python_codegen.md)

[Chapter 3 - Internal Representation reference](ch3_ir_reference/ir_ref.md)

[Chapter 4 - Extended python code generator](ch4_extended_python_codegen/extended_python_codegen.md)

[Chapter 5 - Refactoring a switch/case state machine](ch5_refactor_switch_case_machine/c_switch_case_refactor.md)

The folder `project` of chapters 2, 4 and 5 has the finished drawing, template and program. The programs of these
chapters read the keyboard with functions of Windows (`msvcrt`, `conio.h`), so they run there only. Drawing and
generating the code works everywhere.
