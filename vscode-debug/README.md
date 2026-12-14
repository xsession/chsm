# CHSM in debug sessions

Shows where the state machines of a program are while you debug it in VS Code: the state, the movement along the
transitions, and a heat map of where it spends its time. For [cortex-debug](https://github.com/Marus/cortex-debug), and any
other debugger that can evaluate an expression.

1. Install it: open this folder's parent in VS Code and link the extension,
   `ln -s "$PWD/vscode-debug" ~/.vscode/extensions/xsession.chsm-debug-0.1.0`, or package it with `npx @vscode/vsce package`.
2. It runs CHSM with Python 3.10 or newer and `jinja2`. A packaged extension needs the setting `chsm.debug.home` (this
   repository), or CHSM installed in Python (`pip install .`).
3. In your project: *CHSM: Follow a State Machine…*, choose the drawing, name the variable. Then debug as usual.

```json
"chsm.debug.machines": [
  { "drawing": "oven.html", "variable": "oven", "watch": ["oven.left"] }
]
```

Full description: [docs/sphinx/gui/debug_channel.rst](../docs/sphinx/gui/debug_channel.rst). No build step; `node --test`
runs the tests.

How it is made: `follower.js` listens to the debug adapter, reads the state when the program stops or, with Live Watch,
while it runs, and posts it to CHSM (`live_feed` in `chsm/service.py`, `Debugger` in `chsm/live.py`). `extension.js` starts
CHSM and shows its page. The state names are matched to the drawing by the page.
