"""What is wrong with a drawing. Every problem names the state or transition it belongs to."""
from __future__ import annotations

import re
from dataclasses import asdict, dataclass
from typing import Iterator

from . import cexpr
from .hsm import StateMachine, StateMachineException
from .hsm.parser import Parser, ParserException

KEYWORDS = set("auto break case char const continue default do double else enum extern float for goto if inline int long register restrict "
               "return short signed sizeof static struct switch typedef union unsigned void volatile while bool true false".split())


@dataclass
class Problem:
    level: str                                            # error: no code can be made, or wrong code; warning: look at it
    message: str
    object: str = ""                                      # id of a state, an initial state or a transition

    def as_dict(self) -> dict[str, str]:
        return asdict(self)


def title(state: dict) -> str:
    found = re.match(r"\s*([A-Za-z_]\w*)", state["title"])
    return found[1] if found else state["title"]


def check(model: dict) -> list[Problem]:
    found = [*_states(model), *_transitions(model), *_functions(model)]
    if not any(p.level == "error" for p in found):
        try:
            data = StateMachine(model).data
        except StateMachineException as error:
            found += [Problem("error", message, number) for number, message in error.errors]
        else:
            found += [*_flat(model, data["states"]), *_kind(model, data)]
    seen, out = set(), []
    for problem in sorted(found, key=lambda p: p.level):
        if (problem.message, problem.object) not in seen:
            seen.add((problem.message, problem.object))
            out.append(problem)
    return out


def _box(state: dict) -> tuple[float, float, float, float]:
    (x, y), (w, h) = state["pos"], state["size"]
    return x, y, x + w, y + h


def _states(model: dict) -> Iterator[Problem]:
    states, used = model["states"], {}
    for key, state in states.items():
        if state["type"] == "initial":
            out = [t for c in state["connectors"] if (t := model["transitions"].get(model["connectors"][c]["transition"]))]
            if not out:
                yield Problem("error", "This initial state has no transition", key)
            continue
        inside = [states[c] for c in state["children"] if c in states]
        if not [s for s in inside if s["type"] == "initial"] and (inside or key == "__top__"):
            where = "The machine" if key == "__top__" else title(state)
            yield Problem("error" if key == "__top__" else "warning", f"{where} has no initial state" + ("" if key == "__top__" else "; every transition has to lead to one of its substates"), key)
        if len([s for s in inside if s["type"] == "initial"]) > 1:
            yield Problem("error", f"{title(state)} has more than one initial state", key)
        if key == "__top__":
            continue
        called = "(" in state["title"]
        if not re.fullmatch(r"\s*[A-Za-z_]\w*\s*(\(.*\)\s*)?", state["title"]):
            yield Problem("error", f"{state['title']!r} is no name for a state: letters, digits and _ only", key)
        elif title(state) in KEYWORDS:
            yield Problem("error", f"{title(state)} is a word of C", key)
        elif not called:
            if title(state) in used:
                yield Problem("error", f"Two states have the name {title(state)}", key)
            used[title(state)] = key
        parent = states.get(state["parent"] or "", None)
        x1, y1, x2, y2 = _box(state)
        if parent and parent["type"] != "top":
            px1, py1, px2, py2 = _box(parent)
            if x1 < px1 or y1 < py1 or x2 > px2 or y2 > py2:
                yield Problem("warning", f"{title(state)} sticks out of {title(parent)}", key)
        for other_id, other in states.items():
            if other_id > key and other["type"] == "normal" and other["parent"] == state["parent"]:
                ox1, oy1, ox2, oy2 = _box(other)
                if x1 < ox2 and ox1 < x2 and y1 < oy2 and oy1 < y2:
                    yield Problem("warning", f"{title(state)} and {title(other)} lie on top of each other", key)
        try:
            for signal in Parser().parse("\n".join(state["text"])):
                if signal["name"] in ("entry", "exit", "init") and "" not in signal["guards"]:
                    yield Problem("error", f"{title(state)}: {signal['name']} cannot have a guard", key)
        except ParserException as error:
            yield Problem("error", f"{title(state)}: {error}", key)


def _transitions(model: dict) -> Iterator[Problem]:
    states = model["states"]
    for key, transition in model["transitions"].items():
        ends = [model["connectors"].get(transition[e] or "", {}).get("parent") for e in ("start", "end")]
        if any(e not in states for e in ends):
            yield Problem("error", f"The transition {transition['label']!r} is not connected at both ends", key)
            continue
        start, end = states[ends[0]], states[ends[1]]
        if end["type"] == "initial":
            yield Problem("error", "A transition cannot lead to an initial state", key)
        try:
            signals = Parser().parse(transition["label"], target=ends[1])
        except (ParserException, IndexError) as error:
            yield Problem("error", f"{transition['label']!r}: {error or 'cannot be read'}", key)
            continue
        if start["type"] == "initial":
            if end["parent"] != start["parent"]:
                yield Problem("error", "An initial transition stays inside of its state: it leads to a direct substate", key)
            if any(s["name"] or "" not in s["guards"] for s in signals):
                yield Problem("warning", f"An initial transition has only functions; the signal or guard in {transition['label']!r} is not used", key)
        elif any(not s["name"] and "" in s["guards"] for s in signals):
            yield Problem("error", f"A transition from {title(start)} has neither a signal nor a guard, so it is never taken", key)
        elif start["type"] == "normal" and "(" in start["title"]:
            yield Problem("warning", f"{start['title']} is the result of a function; a transition cannot start there", key)


def _functions(model: dict) -> Iterator[Problem]:
    for name, text in (model.get("code") or {}).items():
        body = re.sub(r"^\([^)]*\)[ \t]*(\n|$)", "", text)
        try:
            cexpr.statements(re.sub(r"\bself\b", "me", body))
        except cexpr.CError as error:
            yield Problem("warning", f"{name.removesuffix('()')}(): the simulation cannot read this: {error}")


def _kind(model: dict, data: dict) -> Iterator[Problem]:
    """What only one of the two kinds of machine can do."""
    if model.get("kind") == "simple":
        for name in sorted(f for f in data["user_funcs"] if f in ("chsm_defer", "chsm_recall")):
            yield Problem("warning", f"{name}() belongs to CRF: a simple machine has no queue. Make it CRF-based (Code), or write the function yourself")
    elif model.get("kind") == "crf":
        titles = {s["title"]: key for key, s in data["states"].items() if s["type"] == "normal"}
        for name in sorted(titles.keys() & set(data["user_signals"])):
            yield Problem("error", f"{name} is a state and a signal; a CRF-based machine needs two names", titles[name])


def _flat(model: dict, flat: dict) -> Iterator[Problem]:
    """What shows only in the finished machine."""
    ids = {s["title"]: key for key, s in flat.items() if s["type"] == "normal" and key != "__top__"}
    first = flat["__top__"]["sys_signals"]["init"]["target_title"]
    if first not in ids:
        yield Problem("error", f"{first} has no initial state for its substates")
        return
    edges: dict[str, set[str]] = {}
    chooses = False
    for key, state in flat.items():
        branches = [(guard, name) for name, s in state["signals"].items() for guard in s["guards"].values()] + [(g, "") for g in state["guards"].values()]
        for guard, _name in branches:
            if guard["target"] and guard.get("target_type") == "call":
                chooses = True
            elif guard["target"] and guard["target_title"] not in ids:
                yield Problem("error", f"{guard['target_title']} has no initial state for its substates", guard.get("transition", ""))
            elif guard["target"]:
                edges.setdefault(key, set()).add(ids[guard["target_title"]])
        if key in ids.values() and not any(g["target"] for g, _ in branches):
            yield Problem("warning", f"No transition leads out of {state['title']}", key)
    if chooses:                                           # a function picks a state: any one can be reached
        return
    reached, ahead = set(), [ids[first]]
    while ahead:
        at = ahead.pop()
        if at not in reached:
            reached.add(at)
            ahead += edges.get(at, ())
    for name, key in ids.items():
        if key not in reached:
            yield Problem("warning", f"{name} is never reached", key)
