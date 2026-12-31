# Troubleshooting

The messages CHSM really prints, and what to do. On the command line every failure is one line that begins with
`chsm:` and the exit code is 1. In the editor the same text appears as a notice at the bottom of the page.

## Starting

| Message | Cause | Fix |
| --- | --- | --- |
| `chsm: command not found` | the package is not installed, or its scripts are not on the path | `pip install -e .` in the repository, or use `python -m chsm` there |
| `No module named jinja2` | Jinja2 is missing (only with `python -m chsm` without installation) | `pip install "jinja2>=3.1"` |
| `pip` refuses to install the package | it requires Python 3.10 or newer | use Python 3.10 or newer |
| `chsm: doc/lamp.html does not exist`, `chsm: [Errno 2] No such file or directory: ...` | the path of the file is wrong | check the path; `chsm` alone opens an empty machine |
| the browser does not open | no browser is registered on this system | open the printed address `http://127.0.0.1:<port>/` by hand |
| `chsm: ... Address already in use` | the port of `--port` is taken | choose another one, or leave `--port` out |
| `only for the editor's own page` (403) | the page was opened under another name than `127.0.0.1` or `localhost`, for example through a proxy or from another computer | open the printed address on the same computer |
| `CHSM does not answer: is the program still running?` | the `chsm` program in the terminal was ended | start it again and reload the page; save first if you can |

## Files

| Message | Cause | Fix |
| --- | --- | --- |
| `there is no state machine in this file` | the `.html` file is not a drawing of CHSM | open a file that CHSM saved |
| `this is not a drawing of CHSM: it has no states` | the JSON in the file is not a model | restore the file from version control |
| `the data of the state machine cannot be read: ...` | the JSON inside the file is damaged, often by a hand edit or a merge | repair the JSON in `<pre id="chsm-json-data">`, or restore the file |
| `... is outside of the folders of this editor` | the editor may only reach the folder it was started in, the folder of the opened file, and `--root` folders | start it with `--root <folder>` |
| `lamp.html is already there` | *Save as* would overwrite a file | choose another name |
| `a drawing is an .html file; .qmodel saves the machine for QP` | *Save* with another file ending | use `.html` or `.qmodel` |
| `No drawings in this folder.` | the files dialog lists only drawings, `.qmodel` files and headers with jobs | go to the folder of your drawing |

## Check

`chsm check` prints `file: level: message`. Errors stop the code generation; warnings do not.

| Message | Fix |
| --- | --- |
| `The machine has no initial state` | add an initial state (`i`) with a transition to the first state, or select a state and press **Begin here** |
| `X has no initial state; every transition has to lead to one of its substates` | give the state `X` an initial state, or end every transition at a substate |
| `This initial state has no transition` | draw a transition from the dot to a state |
| `An initial transition stays inside of its state: it leads to a direct substate` | end it at a state directly inside |
| `A transition from X has neither a signal nor a guard, so it is never taken` | write a signal or a guard on it |
| `The transition '...' is not connected at both ends` | draw it from border to border, or delete it |
| `'my state' is no name for a state: letters, digits and _ only` | rename the state |
| `X is a word of C` | rename the state; `if`, `int`, `switch` and the like cannot be names |
| `Two states have the name X` | give each state its own name |
| `X is a state and a signal; a CRF-based machine needs two names` | rename one of them |
| `X: entry cannot have a guard` | remove the guard; decide inside the function |
| `Expected "/" in "..."` | a label does not follow `SIGNAL [guard()]/ action()`; several actions need braces: `/ {one(); two()}` |
| `X is never reached` | no transition leads there; add one or delete the state |
| `No transition leads out of X` | a warning only: the machine stays there for ever |
| `X sticks out of Y`, `X and Y lie on top of each other` | move or resize the states, or press **Draw it anew, in order** |
| `f(): the simulation cannot read this: ...` | the C body uses something the simulation does not know (pointers, arrays); the generated code is still right |
| `chsm_defer() belongs to CRF: a simple machine has no queue...` | make the machine **CRF-based** in the tab *Code* |

## Simulation and tests

| Message | Cause | Fix |
| --- | --- | --- |
| ``variables, line 2: '...' is not like `uint16_t count = 0;` `` | a line of the variables is not a C declaration | one variable per line: type, name, optional value |
| `f() calls itself without an end` | a body loops for ever | correct the C in the drawing |
| `f() has to return a state, not ...` | a function that chooses a state returned something else | return a state, like `LAMP_STATE_ON` |
| `this simulation has ended; start it again` | the drawing changed, or the program was started anew | press **Start** |
| `The machine is in X: this transition does not leave from there` | you clicked a transition of another state | click one that stands out, or send an event |
| a guard always answers no | it has no C body | switch it on under *Guards answer*, or write its body |
| `chsm: there is no test in these drawings` | `chsm test` found no saved test | in the editor: *Simulate*, send events, **Keep as a test**, then **Save** |
| `FAILED: name: step 3, TICK: state off, not on` | the machine no longer does what the test expects | correct the drawing, or press **Expect this from now on** in the editor |
| `the machine has no event X` | a test sends a signal that was renamed or removed | delete the test and record it again |
| exit code 1 although all tests pass | `--transitions N` is not met | read the lines `not taken: ...` and add tests for them |

## Code

| Message | Cause | Fix |
| --- | --- | --- |
| `no jobs for lamp.html: write them into .chsm/settings.json, or use one of the built-in targets` | `chsm run` found no jobs for this file | use `chsm generate lamp.html`, or add the file to `.chsm/settings.json` |
| `C code: the folder ... does not exist` | the `output` or `headers` folder of a job is missing | make the folder |
| `...: 'output' is missing`, `...: 'template' is missing` | a job is incomplete | a job needs `target` and `output`, or `template` and `output` |
| `...: TemplateNotFound in my.jinja: ...` | the template of a job is not in `chsm/templates` or in the `.chsm` folder | put the file into the `.chsm` folder beside `settings.json` |
| `...: the marks '...' and '...' were not found` | an `insert` job did not find its two marked lines | put both marks into the output file |
| `lamp_functions.c is yours and has no lamp_blink yet` | the drawing has a new function; CHSM does not change your file | write the function in your file; its prototype is in `lamp.h` |
| my change in `lamp.c` is gone | `lamp.c` and `lamp.h` are generated | change the drawing or `lamp_functions.c` |
| `on: a transition without a signal has no counterpart in QModel` | QModel cannot express a transition with only a guard | keep the machine as a drawing, or give the transition a signal |
| CMake: `Say where the CRF library is: cmake -B build -DCRF_DIR=<chsm>/languages/c/c_rf` | a CRF-based module does not know where the library is | pass `-DCRF_DIR=` with the path of `languages/c/c_rf` |

## The CRF library and the C modules

| Message | Cause | Fix |
| --- | --- | --- |
| `undefined reference to 'atomic_fetch_add_u16'` | on a microcontroller the program supplies the two atomic functions | write them, see [Interrupts and threads](crf.md#interrupts-and-threads) |
| `undefined reference to 'crf'` | the macros use a variable that the program defines | write `crf_tst crf;` in one of your files |
| `CRF_NEW()` returns `NULL` | no pool has a free block that is large enough | more blocks, or larger ones; look for events that were lost in a full queue |
| events are missing | the queue was full: look at `fault_cnt` of `event_q_st` | a longer queue (a power of two), or call `CRF_STEP()` more often |
| nothing works after `CHSM_CFG_LITE` was set | the library was compiled without it, so the structs differ | give the setting to the library and to every file that includes its headers |
| CMake: `include could not find requested file: cmake_utils` | the submodules are missing | `git submodule update --init languages/c/cmake_utils languages/c/unity` |
| `'MY_SENSOR_REG_ID' undeclared` in a new driver | the draft was made by an older `chsm new`, which left the registers out | make it again, or [write them](c-modules.md#a-new-driver-for-a-sensor) |

## Live

| Message | Cause | Fix |
| --- | --- | --- |
| `serial ports need pyserial: pip install pyserial` | pyserial is not installed | `pip install pyserial` |
| `which serial port? ...` | the field *Port* is empty | type the port; the message lists those that were found |
| `Waits for the system to connect` | with *A program connects to this port*: nothing has connected to port 9999 yet | start your program, and let it connect to `127.0.0.1:9999` |
| `the other side closed the connection` | the emulator or the server at the other end stopped | start it again, then **Connect** |
| connected, but nothing moves | the program does not write the lines | compile the C with `-DLAMP_TRACE` (the name of your machine in capitals) and check that its text reaches the port |
| `Not in this drawing: ...` | the system reports states that the drawing does not have | open the drawing that the program was generated from |
| `N messages came too fast and are missing.` | the page cannot keep up | the heat is then not exact; report fewer events |
| `This connection can only read...` | a click on a transition needs a way to write to the system | use a serial port, a socket, or a debug session |
| `OpenOCD: ...`, `OpenOCD closed the connection` | OpenOCD refused the read, or ended | check that OpenOCD runs and that its Tcl port (6666) is the one in the field |
| `lamp.elf has no variable lamp...` | the name of the variable is not in the ELF file | give the name of the global variable of the machine, or its address |

## Still stuck

Run `chsm check` on the drawing first: most problems with simulation and code begin with an error there. The
[reference](reference.md) has the exact syntax of labels, jobs and the lines a running system reports.
