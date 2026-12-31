# Reference

What a user of CHSM needs to look up: the labels, the drawing file, the command line, the languages, the jobs of a
project, the HTTP API and the lines a running system reports. Each section names the source file that is the truth.

## Labels

The text in a state and on a transition has one form (parser: `chsm/hsm/parser.py`):

```text
SIGNAL [guard()]/ action()
```

Every part can be left out.

| You write | Meaning |
| --- | --- |
| `SWITCH` | on a transition: taken when the event `SWITCH` comes |
| `SWITCH/ lamp_on()` | the event, then an action |
| `SWITCH [is_dark()]/ lamp_on()` | only when the guard answers yes |
| `SWITCH/ {one(); two()}` | several actions, in this order |
| `[lamp_is_over(3)]` | no signal, only a guard: tried after every event that the state handles |
| `entry/ lamp_on()` | in a state: runs when the state is entered |
| `exit/ lamp_off()` | in a state: runs when the state is left |
| `TICK/ lamp_count()` | in a state: an internal event, handled without leaving the state |

Rules:

- Names are C identifiers: letters, digits and `_`. A state cannot have the name of a C keyword.
- Functions can have parameters: `lamp_is_over(3)`, `send("text", self->count)`.
- `entry`, `exit` and `init` cannot have a guard.
- A transition from an initial state (the black dot) has only actions, and leads to a direct substate.
- A state whose name is a call, like `s_history()`, is not a state but *a function that chooses the state*. A
  transition can end there; it cannot start there. In C the function returns a state like `LAMP_STATE_ON`.

### Variables and function bodies

A drawing can carry the variables of its machine and the C of its functions (tab *Edit*).

```c
bool lit = false;
uint16_t ticks = 0;  // since it is on
```

One variable per line, written as in C. The comment after `//` goes into the generated code.

A function body is plain C. `self` is the machine, so a variable is `self->ticks`. A first line in parentheses names
the parameters:

```c
(uint16_t limit)
return self->ticks >= limit;
```

The simulation runs these bodies without a compiler (`chsm/cexpr.py`). It knows statements, expressions, `if`, `while`,
`for`, `switch`, and integers with the width of their type. It does not know pointers beyond `self->`, or arrays. A
body it cannot read is a warning in *Check*; the generated code is not affected.

## The drawing file

A drawing is an `.html` file. Any browser shows it. The model is JSON inside the element
`<pre id="chsm-json-data">`; everything else in the file is the picture and is written anew at every save
(`chsm/drawing.py`).

| Key | Content |
| --- | --- |
| `states` | every state by id. `__top__` is the machine itself. Each has `title`, `text` (its lines), `type` (`top`, `normal`, `initial`), `parent`, `children`, `connectors`, `pos`, `size` |
| `connectors` | the ends of the transitions: `parent` (a state), `side`, `offset`, `dir`, `transition` |
| `transitions` | each with `start` and `end` (connectors), `label`, `vertices`, `label_pos` |
| `notes` | comments by name: `SWITCH` for a signal, `lamp_on()` for a function |
| `variables` | the variables as text, as in C |
| `code` | the C bodies of the functions, by name |
| `kind` | `simple`, `crf`, or empty (see below) |
| `tests` | the saved tests: `name`, `compare` (`all` or `state`), `steps` with `send`, `yes`, `state`, `calls`, `variables` |
| `view` | where the paper was when it was saved |

Older drawings lack some keys; they are added when the file is read.

Other formats:

| Format | Read | Write |
| --- | --- | --- |
| QModel (`.qmodel`, of QP/QM) | yes | yes |
| draw.io (`.drawio`) | no | yes |

`chsm convert` prints a warning for everything in a QModel file that CHSM draws differently, for example a history
state.

## Command line

`chsm` with no command, or with a file, is `chsm edit`. `python -m chsm` is the same program. Source: `chsm/__main__.py`.

| Command | What it does |
| --- | --- |
| `chsm [edit] [file]` | opens the editor in the browser |
| `chsm new <name> [folder]` | makes a new module: drawing, code and test |
| `chsm check <files>` | prints what is wrong with drawings |
| `chsm test <files>` | runs the tests that are saved in drawings |
| `chsm generate <file>` | writes code with one of the built-in targets |
| `chsm run <files>` | runs the jobs of `.chsm/settings.json` |
| `chsm convert <source> <target>` | `.qmodel` to a drawing, or a drawing to `.qmodel` |
| `chsm --version` | prints the version |

Options:

| Command | Option | Meaning |
| --- | --- | --- |
| `edit` | `--port N` | the TCP port; default 0, a free one chosen by the system |
| `edit` | `--no-browser` | do not open the browser; the address is printed |
| `edit` | `--root FOLDER` | another folder whose drawings the editor may open; can be repeated |
| `new` | `-k`, `--kind` | `simple` (plain C, no library), `crf` (a CRF-based machine), `driver` (the default: the draft of a CRF module for a sensor on I2C, see [C modules](c-modules.md#a-new-driver-for-a-sensor)) |
| `generate` | `-t`, `--target` | a target of the table below, or `qmodel`; default: the C that the drawing says, `c` or `crf` |
| `generate` | `-o`, `--output` | the folder; default: beside the drawing |
| `generate` | `-n`, `--name` | the name of the machine; default: the name of the file |
| `test` | `--junit FILE` | also write the results as JUnit XML |
| `test` | `--transitions PERCENT` | fail when the tests take fewer of the transitions |

Exit codes:

| Command | Exit code 1 when |
| --- | --- |
| `check` | a drawing has an error (warnings alone give 0) |
| `test` | a test fails, the drawings have no test at all, or the transitions are below `--transitions` |
| all | the command could not be done; the reason is printed as `chsm: ...` |

The exit code is 2 when the command line itself is wrong, for example an unknown option or target.

The editor serves `http://127.0.0.1:<port>/` and answers only to pages of its own address. Ctrl+C ends it.

## Languages

`chsm generate -t <target>`, or the tab *Code*. Source: `TARGETS` in `chsm/project.py`; one Jinja template per file in
`chsm/templates/`.

| Target | Language | Files (`lamp`) |
| --- | --- | --- |
| `c` | C, simple machine (no library) | `lamp.h`, `lamp.c`, `lamp_functions.c`\*, `lamp_config.h`\* |
| `crf` | C, CRF-based machine (queues, pools) | `lamp.h`\*, `lamp_functions.h`, `lamp.c`, `lamp_functions.c`\*, `lamp_config.h`\* |
| `cpp` | C++ | `lamp.hpp`, `lamp.cpp`, `lamp_config.h`\* |
| `csharp` | C# | `Lamp.cs` |
| `rust` | Rust | `lamp.rs` |
| `java` | Java | `Lamp.java` |
| `python` | Python | `lamp.py` |
| `typescript` | TypeScript | `lamp.ts` |
| `javascript` | JavaScript | `lamp.mjs` |
| `verilog` | Verilog | `lamp.v` |
| `vhdl` | VHDL 2008 | `lamp.vhd` |
| `drawio` | draw.io | `lamp.drawio` |

\* These files are **yours**: CHSM writes them once and never again. When the drawing has a function or signal that
your file lacks, CHSM prints `lamp_functions.c is yours and has no <name> yet`. A file with nothing in it is not
written; `lamp_config.h` holds the constants of the machine and exists only when the machine has some.

All languages get the same flattened machine, so they behave alike. The C bodies of the drawing are used in C and
C++; the other languages carry them as a comment in a function that you override.

### Simple or CRF-based

A drawing says which kind of machine it is in C. Choose it in the tab *Code*.

| | Simple | CRF-based |
| --- | --- | --- |
| needs | nothing | the library in `languages/c/c_rf` |
| an event | a call: `lamp_dispatch(&lamp, LAMP_SWITCH)` is done when it returns | is put into the queue of the machine: `CRF_POST(&event, &lamp)`, also by an interrupt |
| events with data, defer and recall, several machines | no | yes |
| functions get | `lamp_t *self` and their parameters | `chsm_tst *self`, the event, and their parameters |

A drawing that does not say is CRF-based when its jobs use the CRF templates or it calls `chsm_defer()` or
`chsm_recall()`; otherwise it is simple.

## Jobs: `.chsm/settings.json`

A project that wants its files in certain folders, or templates of its own, describes that in `.chsm/settings.json`
(or `.chsm/<name>.json`) in the folder of the file or in one above it. `chsm run inc/lamp.h` and the button in the tab
*Code* run the jobs. Source: `Project` in `chsm/project.py`.

```json
{
    "lamp.h": {
        "drawing": "../doc/lamp.html",
        "jobs": [
            { "title": "C code", "target": "c", "output": "../src", "headers": "../inc" }
        ]
    }
}
```

Each key is the name of a file, usually the header of the machine. Paths are relative to that file.

| Key of a job | Meaning |
| --- | --- |
| `title` | the name of the job in messages |
| `target` | a built-in target; then `output` is a folder, and `headers` an optional folder for the headers |
| `template` | instead of `target`: a template of `chsm/templates`, or a file in the `.chsm` folder; then `output` is the file to write |
| `template_params` | values for the template, as `data.template_params` |
| `language` | gives the template `data.machine`: the machine prepared for a language of `chsm/languages.py` |
| `insert` | `{"start_mark": ..., "end_mark": ...}`: replace only what stands between two marked lines of an existing file |
| `once` | write the file only when it is not there yet |
| `raw_data` | gives the template the drawing itself, as `data.raw_data` |
| `dump_ir` | also write a `.json` beside the drawing with everything the template gets |

To write a template of your own, follow the [template tutorial](tutorial/index.md); its
[chapter 3](tutorial/ch3_ir_reference/ir_ref.md) describes the data a template gets.

## HTTP API

The editor page talks to its server with JSON. Another program can do the same. Source: the `do_...` methods of
`Service` in `chsm/service.py`, served by `chsm/server.py`.

- `GET /` and other paths: the files of the page.
- `POST /api/<name>` with a JSON body (`Content-Type: application/json`): one request. The answer is JSON. An error is
  status 400 with `{"error": "..."}`.
- `GET /api/events`: a stream (`text/event-stream`) of what a running system reports.

!!! note
    The server listens on `127.0.0.1` only, and refuses requests whose `Host` or `Origin` is not its own address
    (status 403).

| Request | Body | Answer |
| --- | --- | --- |
| `start` | | version, targets, kinds, folders, an empty model |
| `list` | `path` | the folders and drawings there |
| `open` | `path` | `model`, `name`, `path`, `kind`, `jobs`, `warnings` |
| `save` | `path`, `model`, `svg`, `new` | `path`, `name`, `jobs` |
| `edit` | `model`, `command` | the changed `model`, and what to select |
| `check` | `model` | `problems`: `level`, `message`, `object` |
| `generate` | `model`, `name`, `target` | `files`: name to text |
| `write` | `model`, `name`, `target`, `folder` | `written`, `missing` |
| `run` | `model`, `path` | `written` |
| `simulate` | `model`, `answers` | a simulation: `id`, `state`, `active`, `signals`, `enabled`, `guards`, `answers`, `variables`, `log`, `transition` (the last one taken), `ways` (what can be taken now) |
| `send` | `id`, `signal`, `answers` | the simulation after the event |
| `fire` | `id`, `transition`, `answers` | the simulation after this transition |
| `record` | `id`, `name` | `test`: the run as a test |
| `expect` | `model`, `test` | `test` with what the machine does now |
| `test` | `model` | `tests`, `failed`, and the `states` and `transitions` they went through |
| `live_sources` | | the sources and the serial ports found |
| `live_start` | `source`, `options` | the state of the connection |
| `live_stop` | | |
| `live_send` | `text` | `sent` |
| `live_feed` | `messages`, `t`, `running`, `ended` | for a debugger that reports what it reads |
| `live_map` | `model` | which movement is which transition |
| `new_module` | `folder`, `name`, `kind` (`simple`, `crf`, `driver`), and for a driver the fields that `start` names in `module` | `path`, `open` |

The commands of `edit` are the functions listed in `EDITS` in `chsm/edit.py`, for example
`{"do": "add_state", "title": "off"}`.

The page also reads these parts of its address: `?open=<path>` opens a drawing, `?theme=light` or `dark`,
`?live=<source>` connects at once, `?machine=<name>` follows that machine.

## What a running system reports

The tab *Live* reads lines of text. Other output between the lines does no harm. Source: `chsm/live.py`.

```text
@lamp off SWITCH on
@lamp - - off
@lamp off SWITCH on 12.5
```

The words are: the machine, the state before, the signal, the state after. `-` stands for what is not known, or for
the beginning. A fifth word is the time in seconds, for a system that knows it better than the PC that listens.

The other way, a line `@lamp SWITCH` sent to the system is an event for the machine.

The simple C of CHSM does both when it is compiled with `-DLAMP_TRACE`:

- `lamp_trace()` in `lamp_functions.c` prints the line with `printf`. It is yours: send the line any other way. With
  `-DLAMP_TRACE_OWN` the default is left out and you write the function yourself.
- `lamp_command(&lamp, line)` takes a received line and dispatches its event. It returns whether the line was one.

Also understood:

- lines of JSON: `{"type": "state", "active": ["off"]}`, `{"type": "variables", "vars": {"count": 3}}`,
  `{"type": "event", "name": "..."}`, `{"type": "state_change", "module": ..., "from": ..., "to": ..., "signal": ...}`,
  `{"type": "reset"}`;
- the log of the CRF templates with `debug_prefix`: `lamp_s_off --SWITCH-->`.

| Source (`live_start`) | Fields and defaults |
| --- | --- |
| `serial` | `device` (for example `/dev/ttyUSB0`, `COM3`), `baud` 115200 |
| `connect` | `host` localhost, `port` 3456 |
| `listen` | `port` 9999, on this computer |
| `openocd` | `elf`, `variable`, `offset` 0, `size` 1 (bytes: 1, 2 or 4; 4 for CRF), `host` localhost, `port` 6666 (the Tcl port of OpenOCD), `period` 20 ms |
| `debugger` | fed by the VS Code extension |

The OpenOCD source reads the state variable while the processor runs. It sees no signals, and nothing that lasts
shorter than its period.

## The C library and the modules

| Folder | Content |
| --- | --- |
| `languages/c/c_rf` | [the CRF library](crf.md): `chsm`, `crf`, `cqueue`, `cpool`, `cevent`, `cvalue`, `cbits` |
| `languages/c/modules` | [modules built on CRF](c-modules.md): bus masters, device drivers, CANopen |
| `vscode-debug` | the VS Code extension, see its [README](../vscode-debug/README.md) |

How to build the C tests is in [C modules](c-modules.md#build-and-test).
