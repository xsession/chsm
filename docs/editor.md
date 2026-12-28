# The editor

The editor is a web page that CHSM serves on your own computer. Start it with `chsm` (an empty machine) or
`chsm doc/lamp.html` (a drawing). If you have not used it yet, read [Getting started](getting-started.md) first.

The screen has four parts: the bar at the top, the drawing, the linear view, and the panel at the right.

![The editor: the drawing, the linear view and the panel](images/editor.png)

## The bar

| Control | What it does |
| --- | --- |
| the file name, **Open** | the files dialog: choose another drawing (Ctrl+O) |
| **New** | an empty machine |
| **Save** | writes the drawing (Ctrl+S); the first time it asks where |
| undo, redo | Ctrl+Z, Ctrl+Y |
| **Drawing**, **Both**, **Linear** | which of the two views you see |
| light or dark | the colours of the page |
| **?** | the list of keys |
| panel | shows or hides the panel |

A dot beside the name means that there are changes that are not saved.

The files dialog shows only what CHSM can open: drawings (`.html`), QModel files (`.qmodel`) and headers (`.h`) that
have jobs in `.chsm/settings.json`. It reaches the folder that `chsm` was started in, the folder of the file you gave
it, and every folder you named with `--root`.

## The drawing

States are boxes inside of each other. A state lies inside the state that contains it on the paper.

| Tool or key | What it does |
| --- | --- |
| **State** (`s`) | a state where the mouse is |
| **Initial state** (`i`) | the black dot that says where a machine or a state begins |
| **Transition** (`t`) | click on a border, then on the other one; every click between is a corner |
| Space, Backspace | while you draw a transition: the other corner, one corner back |
| **Delete** (`d`, Delete) | removes what is selected |
| **+**, **−**, Ctrl+wheel | zoom |
| **Show all** (`f`) | fits the machine into the view |
| **Draw it anew, in order** | places all states and routes all transitions automatically |
| drag the paper | moves the view |
| Shift+drag a state | moves it without its substates |
| Ctrl+click | selects several states |
| Shift+click a transition | draws the rest of it anew |
| double click on a transition | another corner |

In an empty drawing, the button **Add a state** makes the first one.

## The linear view

The same machine as an outline, in the
[linear statechart notation](https://www.state-machine.com/linear-statechart-notation/): one row for a state, an action
or an event, with the transitions as arrows at the side. What you select, edit or run in one view is so in the other.

| Button or key | What it does |
| --- | --- |
| **+ State** (`s`) | a state after the selected one |
| **+ Inside** (Shift+S) | a state inside the selected one |
| **+ Transition** (`t`) | a transition; drag its arrow to the target |
| **+ Internal** (`e`) | an event that is handled without leaving the state |
| **+ Choice** (`c`) | another branch with a guard |
| ↑, ↓ (Alt+↑, Alt+↓) | moves the row |
| ⇥, ⇤ (Tab, Shift+Tab) | into the state before it, out of its state |
| ✕ | deletes the row |
| F2, Enter | write in the row |
| drag an arrow | to another state; to the empty place, it becomes internal |
| drag a state | into another one; with Alt, before it |

The linear view is the quickest way to *write* a machine. You never have to place a box: the drawing is kept in order
for you.

## The panel

### Edit

Shows what is selected.

- **A state**: its name, and what it does (`entry/`, `exit/`, internal events). **Begin here** makes it the initial
  state. **Add a substate** puts a state inside it.
- **A transition**: its label, `SIGNAL [guard()]/ action()`. **Make it internal** turns it into an event that does not
  leave the state.
- **Nothing** (click on the paper): the name of the machine, its variables written as in C, and all its functions.

Every function that a label names is listed under *Functions*. Open one to write its body in **C** and a **Comment**.
The body runs in the simulation and is written into the generated code. The comment is a tooltip in the drawing and a
comment in the code. Signals can have a comment too.

The syntax of the labels is in the [reference](reference.md#labels).

### Check

Lists what is wrong with the machine. A number on the tab says how many problems there are; it is red when one of
them is an error. Click on a problem to select the state or transition it belongs to.

- An **error** means that no code can be made, or that the code would be wrong.
- A **warning** asks you to look at something, for example a state that is never reached.

The same list on the command line: `chsm check doc/lamp.html`.

### Simulate

![Events are sent to the simulated machine](images/simulate.gif)

Runs the machine in the same order as the generated code.

- **Start** begins at the initial state. **Start again** and **Stop** do what they say.
- **Send an event**: one button for each signal. A pale button is a signal that the present state does not handle.
- **Guards answer**: a switch for each guard that has no C body. It answers *no* until you switch it on.
- **Variables**: the values now.
- **What happened**: the log. `▸` is an event, `→` a state, the other lines are calls, guards with their answer.
- A **click on a transition** in the drawing or in the outline takes it, whatever its guard says. The transitions
  that can be taken now stand out.

Before a simulation starts, the tab shows the **tests** of the drawing:

- **Keep as a test** stores the run you just made: the events, the answers of the guards, and what the machine did at
  each step (state, calls, variables).
- Every test runs again after each change. A failing one says at which step the machine did something else.
- **Play** runs a test step by step in the drawing.
- **Expect this from now on** takes the present behaviour as the right one.
- **Compare actions and variables too**: switch it off and the test looks only at the states.
- **Show on the drawing** colours what the passing tests went through green, and the rest dashed red.

Tests run the simulation, not compiled code. They are saved with the drawing.

### Code

![The Code tab](images/code.png)

Shows the code of the machine, live, in the language you choose.

- **Language**: C, C++, C#, Rust, Java, Python, TypeScript, JavaScript, Verilog, VHDL 2008, draw.io, QModel.
- For C, **Simple** or **CRF-based**: the kind of machine. It is saved with the drawing. See
  [the reference](reference.md#simple-or-crf-based).
- The names of the files are buttons; click on one to read it. **Copy** puts it on the clipboard.
- **Write the files** writes them into the folder in the field beside it.
- **Run the jobs of the project** appears when the drawing has jobs in `.chsm/settings.json`. It saves the drawing and
  runs them.

Files that are yours, like `lamp_functions.c`, are written only once. When your file lacks a function or signal that
the drawing has, the editor says so and leaves the file alone.

### Live

![The views follow a running system, with the heat of its states](images/live.png)

Follows a machine that runs somewhere else: on a board, in an emulator, or in a program on your PC.

1. Choose under **From** where the text of the system comes from.
2. Fill in the fields and press **Connect**.
3. Both views show the active state, each transition as a dot that moves along it, and the **heat**.

| From | For |
| --- | --- |
| Serial port | a board; needs pyserial |
| Serial port over the network, emulated UART | a TCP port that carries text, for example an emulated UART (default `localhost:3456`) |
| A program connects to this port | a program on this computer connects to TCP port 9999 |
| State variable, read by OpenOCD | a board whose program reports nothing; needs the ELF file and the name of the variable |
| Debug session in VS Code (cortex-debug) | used by the extension in [vscode-debug](../vscode-debug/README.md) |

The running program writes one line of text for each event, like `@lamp off SWITCH on`. The generated C does this
when it is compiled with `-DLAMP_TRACE` (the name of the machine in capitals). The format is in the
[reference](reference.md#what-a-running-system-reports).

The **heat** bar appears below the views: **Off**, **Recent** (the last 5 s to 1 h) or **Average** (since it was
connected). A state is warmer the more of the time the machine spends in it; a transition is warmer the more often it
is taken. The tab lists time, visits and mean stay of every state.

**A click on a transition sends its event to the system** is a switch that is off after every connection, because it
makes a real machine do something. It needs a connection that can write: a serial port, a socket, or a debug session.

## On a small screen

On a narrow screen the panel lies over the views. On a phone, buttons at the bottom choose between *Drawing*,
*Linear*, *Edit*, *Simulate*, *Live* and *Code*.
