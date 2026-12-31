# Getting started with CHSM

CHSM is a tool for hierarchical state machines (UML statecharts). You draw a machine, CHSM checks it, runs it on the
screen, and writes its code. It is made for embedded developers who write firmware in C, but it also writes nine other
languages. The C library that comes with it, CRF, runs the generated C on a microcontroller.

What you get:

- **An editor in the browser.** One machine, two views, both editable: a drawing and a linear statechart (an outline).
- **Checks** while you draw: missing initial states, states that are never reached, labels that cannot be read.
- **A simulation**: send events, answer guards, watch states and variables.
- **Tests** kept inside the drawing and run again after every change; JUnit XML for a build server.
- **Code** in C (two kinds), C++, C#, Rust, Java, Python, TypeScript, JavaScript, Verilog and VHDL.
- **Live view** of a running system, real or emulated, with a heat map.
- **A VS Code extension** that shows the machine beside the code in a debug session ([vscode-debug](../vscode-debug/README.md)).

This page takes you from nothing to a tested machine with generated C. It takes about fifteen minutes.

## 1. Install

You need:

| What | Version | Why |
| --- | --- | --- |
| Python | 3.10 or newer | CHSM is a Python package |
| Jinja2 | 3.1 or newer | installed with it; the code generators are Jinja templates |
| a browser | any current one | the editor is a web page |
| CMake and a C compiler | CMake 3.13 or newer | only to build the generated C (step 7) |

From the folder of the repository:

```bash
pip install -e .
chsm --version
```

You should see `1.0.0`.

!!! note
    You can skip the installation. If Jinja2 is already in your Python, `python -m chsm` in the folder of the
    repository does the same as `chsm`.

For the live view over a serial port, also install pyserial: `pip install -e ".[serial]"`.

## 2. Make a first machine

CHSM can make a small, complete example for you. Go to an empty working folder and run:

```bash
chsm new lamp --kind simple
```

It prints `lamp` and makes this folder:

| File | What it is |
| --- | --- |
| `lamp/doc/lamp.html` | the drawing; this is the source of everything else |
| `lamp/inc/lamp.h`, `lamp/src/lamp.c` | generated C; never edit them |
| `lamp/src/lamp_functions.c` | the actions and guards; written once, then yours |
| `lamp/test/main.c`, `lamp/CMakeLists.txt` | a small test program and its build |
| `lamp/.chsm/settings.json` | says where the code goes (the "jobs" of the project) |

The machine is a lamp with two states, `off` and `on`. `SWITCH` turns it on and off. While it is on, every `TICK`
counts, and after three ticks it turns itself off.

!!! note
    `lamp/doc/lamp.html` is a normal web page. Open it in any browser and you see the drawing, without CHSM.

## 3. Open it in the editor

```bash
chsm lamp/doc/lamp.html
```

The terminal shows a line like this, and your browser opens that address:

```text
CHSM 1.0.0: http://127.0.0.1:43127/  (Ctrl+C ends it)
```

The port is a free one that the system chooses, so your number differs. Use `--port 8000` to choose it yourself and
`--no-browser` if you want to open the address by hand. The editor only answers to this computer.

You should see:

- on the left the **drawing**: two boxes, `off` and `on`, a black dot with an arrow to `off`, and three arrows between
  the boxes;
- beside it the **linear** view: the same machine as an outline;
- on the right the **panel** with the tabs *Edit*, *Check*, *Simulate*, *Code*, *Live*.

## 4. Read the machine

Click on the state `on`. The tab *Edit* shows its name and what it does:

```text
entry/ lamp_on()
exit/ lamp_off()
TICK/ lamp_count()
```

Each line is `SIGNAL [guard()]/ action()`:

- `entry/` and `exit/` run when the machine enters or leaves the state.
- `TICK/ lamp_count()` is an *internal* event: it is handled without leaving the state.

Click on an arrow. Its label has the same form. The arrow `[lamp_is_over(3)]` has no signal, only a guard: the machine
tries it after every event it handles in `on`.

Click on the empty paper. *Edit* now shows the machine itself: its name, its **variables** (`bool lit`,
`uint16_t ticks`) and its **functions**. Open `lamp_is_over()`: the C body is in the drawing.

```c
(uint16_t limit)
return self->ticks >= limit;
```

The first line names the parameters. `self` is the machine; its variables are `self->lit` and `self->ticks`.

## 5. Check and simulate

1. Open the tab **Check**. It says *Nothing is wrong with this machine.*
2. Open the tab **Simulate** and press **Start**. The state `off` is marked in both views. Under *Send an event* you
   see the buttons `SWITCH` and `TICK`; `TICK` is pale, because `off` does not handle it.
3. Press **SWITCH**. The machine goes to `on`. Under *Variables*, `lit` is `true` and `ticks` is `0`. Under *What
   happened* you read `▸ SWITCH`, `lamp_on()`, `→ on`.
4. Press **TICK** twice. `ticks` becomes `1`, then `2`. The log shows `lamp_is_over(3) no` each time.
5. Press **TICK** once more. The guard now answers yes: the log shows `lamp_is_over(3) yes`, `lamp_off()`, `→ off`.

You can also click on a transition in the drawing to take it. The ones that can be taken now stand out.

!!! note
    The simulation runs the C that is written in the drawing. A function without a body is only listed in the log, and
    a guard without a body answers *no* until you switch it on under *Guards answer*.

## 6. Keep the run as a test

1. While the simulation still shows your run, press **Keep as a test**, type a name (`three ticks`) and press **Keep**.
2. The tab now says *Tests: it passes*, and that the passing tests were in 2 of 2 states and took 2 of 3 transitions.
3. Tick **Show on the drawing**: what was tested is green, what was not is dashed red. The arrow `on → off: SWITCH`
   is red, because the run never used it.
4. Press **Save** (Ctrl+S). The test is stored in `lamp.html`.

From now on the test runs after every change of the drawing. The same on the command line:

```bash
chsm test lamp/doc/lamp.html
```

```text
lamp/doc/lamp.html: passed: three ticks
lamp/doc/lamp.html: states 2 of 2, transitions 2 of 3
lamp/doc/lamp.html: not taken: on → off: SWITCH
```

## 7. Generate the code

In the editor, open the tab **Code**. *Language* is `C`, and the kind of machine is **Simple**. The files are shown
below; click on a name to read one. **Run the jobs of the project (1)** saves the drawing and writes the files where
`lamp/.chsm/settings.json` says: `lamp/src` and `lamp/inc`.

The same without the editor:

```bash
chsm run lamp/inc/lamp.h
```

Your program uses the machine like this (from `lamp/test/main.c`):

```c
#include "lamp.h"

static lamp_t machine;

lamp_init(&machine);                 /* takes the initial transition */
lamp_dispatch(&machine, LAMP_SWITCH); /* handles one event to its end */
```

To build and run the test program:

```bash
cmake -B lamp/build -S lamp
cmake --build lamp/build
cd lamp/build && ctest
```

Any other language needs no setup. This writes `lamp.py` beside the drawing:

```bash
chsm generate lamp/doc/lamp.html -t python
```

## 8. Change something

1. In the editor, select the arrow `[lamp_is_over(3)]` and change the label to `[lamp_is_over(5)]`.
2. Open **Simulate**. The test now fails, and says at which step the machine did something else.
3. If the new behaviour is what you want, press **Expect this from now on**. If not, undo (Ctrl+Z).
4. Save, and generate the code again.

`lamp.c` and `lamp.h` are written anew every time. `lamp_functions.c` is yours: CHSM never overwrites it. When the
drawing gets a new function that your file does not have yet, CHSM tells you:

```text
lamp_functions.c is yours and has no lamp_blink yet
```

## Where to go next

- [The editor](editor.md): every part of the screen, and the keys.
- [Reference](reference.md): the labels, the drawing file, the command line, the languages, jobs, the HTTP API.
- [Troubleshooting](troubleshooting.md): messages and what to do about them.
- [Tutorial: write your own code template](tutorial/index.md): for a language or a coding style that CHSM does not have.
- [The CRF library](crf.md): machines with queues, events with data, defer and recall. Start one with
  `chsm new my_module --kind crf`.
- [C modules](c-modules.md): bus masters, CANopen and chip drivers that are ready to use.

## Inside embeddyn

CHSM is the *States* workspace of the embeddyn Lab. The Lab serves this same editor from its own process and adds two
live sources: the text of a run, and a variable in the memory of an emulated microcontroller. A drawing can also be one
part of an embeddyn co-simulation.

## Licence

MIT, see [LICENSE](../LICENSE).
