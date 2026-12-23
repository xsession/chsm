"""Saved test sequences: events that are sent to a machine, and what it has to do at each of them.

They are kept in the drawing (``tests``): ``{"name", "compare": "all" | "state", "steps": [{"send", "yes", "state", "calls",
"variables"}]}``. The first step sends nothing: it is the start. ``yes`` lists the guards without C that answer yes in this
step; ``compare: state`` looks only at the state. Coverage counts what the passing tests went through.
"""
from __future__ import annotations

import time
import xml.etree.ElementTree as ET
from typing import Any, Iterable

from . import cexpr
from .project import machine
from .simulate import SimulationError, Simulator


class SequenceError(ValueError):
    """Not a sequence that can be repeated."""


def _seen(simulator: Simulator, begin: int) -> dict[str, Any]:
    """What the machine did since this place in its log."""
    view = simulator.view()
    return {"state": view["state"], "calls": [f"{e['name']}({e['parameters']})" for e in simulator.log[begin:] if e["kind"] == "call"],
            "variables": view["variables"]}


def _do(simulator: Simulator, step: dict) -> dict[str, Any]:
    begin = len(simulator.log)
    simulator.answers = {guard: True for guard in step.get("yes", [])}
    if not step.get("send"):
        simulator.start()
    elif step["send"] not in simulator.signals:
        raise SequenceError(f"the machine has no event {step['send']}")
    else:
        simulator.send(step["send"])
    return _seen(simulator, begin)


def _taking(before: list[dict], model: dict, transition: str, signal: str, yes: set[str]) -> dict:
    """The event, with the answers of the guards, that takes this transition as the program would."""
    if not signal:
        raise SequenceError("this run took a transition that follows by itself after an event; send an event instead of a click on it")
    probe = Simulator(model)
    for step in before:
        _do(probe, step)
    state = probe.data["states"][probe.current]
    guards = {k: g for k, g in state["signals"][signal]["guards"].items()}
    asked = {f"{g['guard_func']}({g['guard_param']})": g for g in guards.values() if g["guard_func"]}
    own = {k for k, g in asked.items() if g.get("transition") == transition}
    step = {"send": signal, "yes": sorted((yes - set(asked)) | (own & set(probe.guards)))}
    _do(probe, step)
    if probe.last != transition:
        raise SequenceError(f"{signal} does not take the transition that was clicked: {' or '.join(sorted(own)) or 'another guard'} "
                            f"decides otherwise in {state['title']}. Send the events that lead there")
    return step


def record(simulator: Simulator, name: str) -> dict[str, Any]:
    """The run of a simulation as a test: each event again, with what the machine did."""
    name = name.strip()
    if not name:
        raise SequenceError("a test needs a name")
    steps: list[dict] = []
    for entry in simulator.history:
        yes = {k for k, v in entry["answers"].items() if v and k in simulator.guards}
        steps.append(_taking(steps, simulator.model, entry["transition"], entry["signal"], yes) if entry.get("transition")
                     else {"send": entry["signal"], "yes": sorted(yes)})
    return expect(simulator.model, {"name": name, "compare": "all", "steps": steps})


def expect(model: dict, test: dict) -> dict[str, Any]:
    """The same events, with what the machine does at them now as what is expected."""
    simulator, steps = Simulator(model), []
    for step in test["steps"]:
        seen = _do(simulator, step)
        steps.append({"send": step.get("send", ""), "yes": list(step.get("yes", [])), **seen})
    return {**test, "steps": steps}


def _differences(step: dict, seen: dict, everything: bool) -> list[str]:
    out = []
    if step.get("state", seen["state"]) != seen["state"]:
        out.append(f"state {seen['state']}, not {step['state']}")
    if everything and step.get("calls", seen["calls"]) != seen["calls"]:
        out.append(f"calls {', '.join(seen['calls']) or 'nothing'}, not {', '.join(step['calls']) or 'nothing'}")
    if everything:
        now = seen["variables"]
        out += [f"{k} is {now[k]}, not {v}" if k in now else f"there is no variable {k}"
                for k, v in step.get("variables", {}).items() if k not in now or now[k] != v]
    return out


def run(model: dict, test: dict) -> dict[str, Any]:
    """One test: {name, ok, message, step, states, transitions, seconds}; ``step`` is the one that went wrong."""
    begun = time.perf_counter()
    result: dict[str, Any] = {"name": test.get("name", ""), "ok": True, "message": "", "step": None, "count": 0, "states": [], "transitions": []}
    states: set[str] = set()
    number, sent = 0, ""
    try:
        if not test.get("steps"):
            raise SequenceError("it has no steps")
        simulator = Simulator(model)
        for number, step in enumerate(test["steps"]):
            sent = step.get("send") or "the start"
            wrong = _differences(step, _do(simulator, step), test.get("compare", "all") != "state")
            states |= set(simulator.active())
            for entry in simulator.log:
                if entry["kind"] == "state":
                    states |= _with_parents(model, simulator.titles[entry["name"]])
            if wrong:
                raise SequenceError("; ".join(wrong))
        result.update(states=sorted(states), transitions=sorted(_taken(simulator)), count=len(test["steps"]) - 1)
    except (SequenceError, SimulationError, cexpr.CError) as error:
        result.update(ok=False, step=number, message=f"step {number}, {sent or 'the start'}: {error}")
    result["seconds"] = round(time.perf_counter() - begun, 4)
    return result


def _with_parents(model: dict, at: str) -> set[str]:
    out = set()
    while at and at != "__top__":
        out.add(at)
        at = model["states"][at]["parent"]
    return out


def _taken(simulator: Simulator) -> set[str]:
    return {t for t in simulator.taken if t in simulator.model["transitions"]}


def run_all(model: dict) -> dict[str, Any]:
    """All tests of a drawing, and what the passing ones went through. Arrows from an initial dot are not counted."""
    tests = [run(model, test) for test in model.get("tests", [])]
    machine_states = [k for k, s in model["states"].items() if s["type"] == "normal" and k != "__top__"]
    arrows = [k for k, t in model["transitions"].items()
              if model["states"].get(model["connectors"].get(t["start"], {}).get("parent"), {}).get("type") == "normal"]
    good = [t for t in tests if t["ok"]]
    states, transitions = ({x for t in good for x in t[key]} for key in ("states", "transitions"))
    return {"tests": [{k: v for k, v in t.items() if k not in ("states", "transitions")} for t in tests],
            "failed": len(tests) - len(good),
            "states": {"all": len(machine_states), "missing": [s for s in machine_states if s not in states]},
            "transitions": {"all": len(arrows), "missing": [t for t in arrows if t not in transitions]}}


def label(model: dict, transition: str) -> str:
    """How a transition is called in a text: "off → on: SWITCH"."""
    t = model["transitions"][transition]
    ends = [model["states"].get(model["connectors"].get(t[end], {}).get("parent"), {}).get("title", "?") for end in ("start", "end")]
    return f"{ends[0]} → {ends[1]}: {t['label'].strip()}"


def rename_state(model: dict, old: str, new: str) -> None:
    """The tests follow a state that gets another name."""
    if not old or sum(s["title"] == old for s in model["states"].values()):      # another one still has the old name
        return
    for test in model.get("tests", []):
        for step in test["steps"]:
            if step.get("state") == old:
                step["state"] = new


def junit(results: Iterable[tuple[str, dict]]) -> str:
    """The results of several drawings, [(name, run_all())], as JUnit XML."""
    root = ET.Element("testsuites")
    for name, result in results:
        tests = result["tests"]
        suite = ET.SubElement(root, "testsuite", name=name, tests=str(len(tests)), failures=str(result["failed"]), errors="0",
                              time=f"{sum(t['seconds'] for t in tests):.4f}")
        for test in tests:
            case = ET.SubElement(suite, "testcase", classname=name, name=test["name"], time=f"{test['seconds']:.4f}")
            if not test["ok"]:
                ET.SubElement(case, "failure", message=test["message"]).text = test["message"]
    ET.indent(root)
    return '<?xml version="1.0" encoding="utf-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"
