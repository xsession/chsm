"""The edits of the linear view. Each changes a model in place and keeps its drawing in order.

``apply(model, {"do": "add_state", ...})`` returns the id of what to select afterwards.
"""
from __future__ import annotations

import re

from . import layout, sequences
from .drawing import DrawingError
from .layout import above, below, ends


def _new(table: dict, prefix: str) -> str:
    number = 0
    while f"{prefix}{number}" in table:
        number += 1
    return f"{prefix}{number}"


def _state(model: dict, key: str, kind: str = "normal") -> dict:
    state = model["states"].get(key)
    if state is None or (kind and state["type"] != kind):
        raise DrawingError("that state is no longer there")
    return state


def _transition(model: dict, key: str) -> dict:
    if key not in model["transitions"]:
        raise DrawingError("that transition is no longer there")
    return model["transitions"][key]


def _initial(model: dict, parent: str) -> str | None:
    return next((c for c in model["states"][parent]["children"] if model["states"][c]["type"] == "initial"), None)


def _normal(model: dict, parent: str) -> list[str]:
    return [c for c in model["states"][parent]["children"] if model["states"][c]["type"] == "normal"]


def _make(model: dict, parent: str, kind: str, title: str, text: list[str]) -> str:
    key = _new(model["states"], "istate_" if kind == "initial" else "state_")
    state = {"pos": [0, 0], "size": [2, 2], "title": title, "text": text, "connectors": [], "parent": parent, "children": [], "type": kind}
    if kind == "normal":
        state["size"] = layout.smallest(state)
    model["states"][key] = state
    model["states"][parent]["children"].append(key)
    layout.place(model, key)
    return key


def _link(model: dict, start: str, end: str, label: str) -> str:
    key = _new(model["transitions"], "trans_")
    ids = []
    for way in ("out", "in"):
        connector = _new(model["connectors"], "conn_")
        model["connectors"][connector] = {"parent": None, "offset": 0, "side": "left", "dir": way, "transition": key}
        ids.append(connector)
    model["transitions"][key] = {"start": ids[0], "end": ids[1], "vertices": [[0, 0]] * 4, "label": label, "label_offset": [0, 0],
                                 "label_anchor": 0, "label_pos": [0, 0]}
    layout.join(model, key, start, end)
    return key


def _unlink(model: dict, key: str) -> None:
    transition = model["transitions"].pop(key)
    for end in ("start", "end"):
        connector = model["connectors"].pop(transition[end], None)
        state = model["states"].get((connector or {}).get("parent") or "")
        if state and transition[end] in state["connectors"]:
            state["connectors"].remove(transition[end])


def _complete(model: dict, parent: str) -> None:
    """A state with substates has an initial one, one without has none; it leads to a direct substate."""
    mark, inside = _initial(model, parent), _normal(model, parent)
    if mark and not inside:
        delete_state(model, mark)
    elif inside:
        mark = mark or _make(model, parent, "initial", "", [])
        out = [k for k, t in model["transitions"].items() if ends(model, t)[0] == mark]
        if not out:
            _link(model, mark, inside[0], "")
        elif ends(model, model["transitions"][out[0]])[1] not in inside:
            layout.join(model, out[0], mark, inside[0])


# states -------------------------------------------------------------------------------------------------
def add_state(model: dict, parent: str = "__top__", title: str = "", after: str = "") -> str:
    if parent != "__top__":
        _state(model, parent)
    taken = {s["title"] for s in model["states"].values()}
    number = 1
    while not title or title in taken:
        title, number = f"state{number}", number + 1
    key = _make(model, parent, "normal", title, ["entry/", "exit/"])
    if after in model["states"][parent]["children"]:
        children = model["states"][parent]["children"]
        children.remove(key)
        children.insert(children.index(after) + 1, key)
    _complete(model, parent)
    return key


def rename(model: dict, state: str, title: str) -> str:
    old = _state(model, state)["title"]
    _state(model, state)["title"] = title.strip()
    sequences.rename_state(model, old, title.strip())
    layout.grow(model, state)
    return state


def set_text(model: dict, state: str, text: str) -> str:
    _state(model, state)["text"] = text.rstrip().split("\n") if text.strip() else []
    layout.grow(model, state)
    return state


def delete_state(model: dict, state: str) -> str:
    parent = _state(model, state, "")["parent"]
    if parent is None:
        raise DrawingError("the top cannot be deleted")
    gone = {state, *below(model, state)}
    for key, t in list(model["transitions"].items()):
        if gone & set(ends(model, t)):
            _unlink(model, key)
    for key in gone:
        del model["states"][key]
    model["states"][parent]["children"].remove(state)
    if state.startswith("istate") is False or _normal(model, parent):
        _complete(model, parent)
    return parent if parent != "__top__" else ""


def set_parent(model: dict, state: str, parent: str, before: str = "") -> str:
    """Moves a state with all it has into another one."""
    old = _state(model, state)["parent"]
    if parent != "__top__":
        _state(model, parent)
    if parent == state or parent in below(model, state):
        raise DrawingError("a state cannot be inside of itself")
    children = model["states"][parent]["children"]
    if old != parent:
        model["states"][old]["children"].remove(state)
        children.append(state)
        model["states"][state]["parent"] = parent
        layout.place(model, state)
        _complete(model, old)
        _complete(model, parent)
        inside = {state, *below(model, state)}
        for key, t in model["transitions"].items():
            if inside & set(ends(model, t)):
                layout.join(model, key, *ends(model, t))
    if before in children and before != state:
        children.remove(state)
        children.insert(children.index(before), state)
    return state


def set_initial(model: dict, state: str) -> str:
    """Makes a state the one that its superstate begins with."""
    parent = _state(model, state)["parent"]
    _complete(model, parent)
    mark = _initial(model, parent)
    key = next(k for k, t in model["transitions"].items() if ends(model, t)[0] == mark)
    layout.join(model, key, mark, state)
    return state


# transitions ----------------------------------------------------------------------------------------------
def add_transition(model: dict, start: str, end: str, label: str = "EVENT") -> str:
    _state(model, start), _state(model, end)
    return _link(model, start, end, label)


def retarget(model: dict, transition: str, end: str) -> str:
    t = _transition(model, transition)
    start = ends(model, t)[0]
    _state(model, end)
    if model["states"][start]["type"] == "initial" and model["states"][start]["parent"] != model["states"][end]["parent"]:
        raise DrawingError("an initial transition leads to a direct substate")
    layout.join(model, transition, start, end)
    return transition


def set_label(model: dict, transition: str, label: str) -> str:
    _transition(model, transition)["label"] = label.strip()
    layout.label(model["transitions"][transition])
    return transition


def delete_transition(model: dict, transition: str) -> str:
    start = ends(model, _transition(model, transition))[0]
    if model["states"][start]["type"] == "initial":
        raise DrawingError("a machine and its states with substates need their initial transition; let it lead elsewhere instead")
    _unlink(model, transition)
    return start


def to_internal(model: dict, transition: str) -> str:
    """The transition no longer leaves: it becomes a line in the text of its state."""
    t = _transition(model, transition)
    start, label = ends(model, t)[0], t["label"].strip()
    if model["states"][start]["type"] == "initial":
        raise DrawingError("an initial transition needs a target")
    _unlink(model, transition)
    model["states"][start]["text"].append(label if "/" in label else f"{label}/")
    layout.grow(model, start)
    return start


def rows(text: list[str]) -> list[tuple[int, int, str]]:
    """The entries of a state's text: (first line, line after the last, text). One can go on until its } ."""
    out, at = [], 0
    while at < len(text):
        end = at + 1
        while end < len(text) and "\n".join(text[at:end]).count("{") > "\n".join(text[at:end]).count("}"):
            end += 1
        if "".join(text[at:end]).strip():
            out.append((at, end, "\n".join(text[at:end])))
        at = end
    return out


def to_external(model: dict, state: str, line: int, end: str) -> str:
    """A line of a state's text becomes a transition."""
    text = _state(model, state)["text"]
    row = next((r for r in rows(text) if r[0] == line), None)
    if row is None or re.match(r"\s*(entry|exit|init)\b", row[2]):
        raise DrawingError("only an event can lead to a state")
    _state(model, end)
    label = " ".join(row[2].split())
    del text[row[0]:row[1]]
    return _link(model, state, end, label.rstrip("/").rstrip() if label.endswith("/") else label)


def set_row(model: dict, state: str, line: int, text: str) -> str:
    """Changes an entry of a state's text; a line behind the last adds one, an empty text takes it away."""
    lines = _state(model, state)["text"]
    row = next((r for r in rows(lines) if r[0] == line), (len(lines), len(lines), ""))
    lines[row[0]:row[1]] = text.rstrip().split("\n") if text.strip() else []
    layout.grow(model, state)
    return state


def move(model: dict, state: str = "", transition: str = "", line: int | None = None, by: int = 1) -> str:
    """One place up (by=-1) or down: a state among its siblings, a transition or a line of text in its state."""
    if transition:
        start = model["states"][ends(model, _transition(model, transition))[0]]
        out = [c for c in start["connectors"] if model["connectors"][c]["dir"] == "out"]
        mine = model["transitions"][transition]["start"]
        at = out.index(mine) + by
        if 0 <= at < len(out):                            # the order of the file is the order of the code
            list_, other = list(model["transitions"]), model["connectors"][out[at]]["transition"]
            a, b = start["connectors"].index(mine), start["connectors"].index(out[at])
            start["connectors"][a], start["connectors"][b] = start["connectors"][b], start["connectors"][a]
            a, b = list_.index(transition), list_.index(other)
            list_[a], list_[b] = list_[b], list_[a]
            model["transitions"] = {k: model["transitions"][k] for k in list_}
        return transition
    if line is not None:
        text = _state(model, state)["text"]
        entries = rows(text)
        at = next((i for i, r in enumerate(entries) if r[0] == line), -1)
        if at >= 0 and 0 <= at + by < len(entries):
            entries[at], entries[at + by] = entries[at + by], entries[at]
            text[:] = [x for r in entries for x in r[2].split("\n")]
        return state
    parent = model["states"][_state(model, state)["parent"]]
    siblings = _normal(model, model["states"][state]["parent"])
    at = siblings.index(state) + by
    if 0 <= at < len(siblings):
        a, b = parent["children"].index(state), parent["children"].index(siblings[at])
        parent["children"][a], parent["children"][b] = parent["children"][b], parent["children"][a]
    return state


def indent(model: dict, state: str) -> str:
    """Into the state before it."""
    siblings = _normal(model, _state(model, state)["parent"])
    at = siblings.index(state)
    if not at:
        raise DrawingError("there is no state before it that it could go into")
    return set_parent(model, state, siblings[at - 1])


def outdent(model: dict, state: str) -> str:
    around = above(model, state)
    if not around:
        return state
    outer = model["states"][around[0]]["parent"]
    siblings = _normal(model, outer)
    at = siblings.index(around[0]) + 1
    return set_parent(model, state, outer, siblings[at] if at < len(siblings) else "")


def arrange(model: dict) -> str:
    layout.arrange(model)
    return ""


EDITS = {f.__name__: f for f in (add_state, rename, set_text, delete_state, set_parent, set_initial, add_transition, retarget, set_label, delete_transition,
                                 to_internal, to_external, set_row, move, indent, outdent, arrange)}


def apply(model: dict, command: dict) -> str:
    command = dict(command)
    do = EDITS.get(command.pop("do", ""))
    if do is None:
        raise DrawingError("unknown edit")
    try:
        return do(model, **command)
    except TypeError as error:
        raise DrawingError(str(error)) from error
