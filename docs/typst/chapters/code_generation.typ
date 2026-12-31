
= Code Generation

== Pipeline

+ *Drawing* --- an HTML file with the machine as JSON inside (`chsm/drawing.py`).
+ *Flattened machine* --- `chsm/hsm` works out what each signal does in each leaf state, with the exit, entry and init functions on the way.
+ *Template* --- one Jinja template per language writes that table (`chsm/languages.py`, `chsm/templates`).

All languages write the same table, so they behave alike. `tests/test_languages.py` runs random machines in each of them and compares them with the simulation.

== Targets

#table(
  columns: (1fr, 1.4fr, 2.6fr),
  table.header([*Target*], [*Files*], [*Your part*]),
  [`c`], [`.h`, `.c`, `_functions.c`], [`_functions.c` is written once, then yours; no library needed],
  [`crf`], [`.h`, `.c`, `_functions.h`, `_functions.c`], [`.h` and `_functions.c` are written once, then yours; runs on the CRF library],
  [`cpp`], [`.hpp`, `.cpp`], [derive from the class and override its functions],
  [`csharp`, `java`], [`.cs`, `.java`], [the same],
  [`python`, `javascript`, `typescript`], [`.py`, `.mjs`, `.ts`], [the same],
  [`rust`], [`.rs`], [implement the trait `Actions`],
  [`verilog`, `vhdl`], [`.v`, `.vhd`], [guards are inputs, functions are outputs high for one clock],
  [`drawio`, `qmodel`], [`.drawio`, `.qmodel`], [for other editors],
)

== Adding a Language

+ Write a Jinja template in `chsm/templates/`.
+ Add the language to `LANGUAGES` in `chsm/languages.py`.
+ Add a target to `TARGETS` in `chsm/project.py`.
+ Add it to `tests/test_languages.py`.

== Command Line

```bash
chsm generate doc/lamp.html -t rust -o src/
chsm run inc/lamp.h
chsm check doc/lamp.html
chsm test doc/lamp.html --junit out/lamp.xml
```
