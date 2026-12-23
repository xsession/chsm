"""Runs a drawing: the same flattened machine, the same order of calls as the generated code.

Functions with a body in the drawing (``code``) run it; of the others only the call is logged. A guard without a body
answers what ``answers`` says, else no.
"""
from __future__ import annotations

import re
from typing import Any, Callable

from . import cexpr
from .project import machine, split

CONSTANTS = {"NULL": 0, "true": True, "false": False}


class SimulationError(ValueError):
    pass


class Simulator:
    def __init__(self, model: dict, answers: dict[str, bool] | None = None, constants: dict[str, Any] | None = None,
                 host: Callable[[str, list], Any] | None = None):
        self.model, self.data = model, machine(model)
        self.answers = dict(answers or {})
        self.host = host                                  # what functions outside of the drawing do
        self.titles = {s["title"]: key for key, s in self.data["states"].items() if s["type"] == "normal" and key != "__top__"}
        self.constants = {**CONSTANTS, **{t: cexpr.Reference(t) for t in self.titles}, **(constants or {})}
        self.types: dict[str, str] = {}
        self.variables: dict[str, Any] = {}
        self.log: list[dict[str, Any]] = []
        self.current = ""                                 # id of the leaf state
        self.last = ""                                    # id of the transition taken last
        self.taken: set[str] = set()                      # ids of all transitions taken so far
        self.history: list[dict[str, Any]] = []           # what was sent to it, with the answers of that moment
        self.steps = 0
        self._declare(self.data["variables"])

    # variables ------------------------------------------------------------------------------------
    def _declare(self, text: str) -> None:
        for number, line in enumerate(text.splitlines(), 1):
            code = re.sub(r"//.*|/\*.*?\*/", "", line).strip().rstrip(";").strip()
            if not code:
                continue
            found = re.fullmatch(r"([A-Za-z_][\w\s]*?)\s+([A-Za-z_]\w*)\s*(?:=\s*(.+))?", code)
            if not found:
                raise SimulationError(f"variables, line {number}: {line.strip()!r} is not like `uint16_t count = 0;`")
            self.types[found[2]] = found[1]
            self.variables[found[2]] = 0
            value = cexpr.Scope(self.variables, self.types, self.constants, self._call).value(found[3]) if found[3] else 0
            self.variables[found[2]] = cexpr.convert(value, found[1])

    # calls ----------------------------------------------------------------------------------------
    def _run(self, name: str, parameters: list[Any]) -> Any:
        body = self.data["code"].get(name)
        if not body:
            return self.host(name, parameters) if self.host else None
        declared = [a.split()[-1].lstrip("*") for a in self.data["arguments"].get(name, [])]
        self.steps += 1
        if self.steps > 10000:
            raise SimulationError(f"{name}() calls itself without an end")
        scope = cexpr.Scope(self.variables, self.types, self.constants, self._call)
        try:
            return scope.run(re.sub(r"\bself\b", "me", body), dict(zip(declared, parameters)))
        except cexpr.CError as error:
            raise SimulationError(f"{name}(): {error}") from error

    def _call(self, name: str, parameters: list[Any]) -> Any:
        """A call from within a body."""
        self.log.append({"kind": "call", "name": name, "parameters": ", ".join(map(_text, parameters)), "inner": True})
        return self._run(name, parameters) or 0

    def _parameters(self, text: str) -> list[Any]:
        out = []
        for part in split(text):
            try:
                out.append(cexpr.Scope(self.variables, self.types, self.constants, self._call).value(re.sub(r"\bself\b", "me", part)))
            except cexpr.CError:
                out.append(cexpr.Reference(part))         # a name of the program around it
        return out

    def _act(self, functions) -> None:
        for name, parameters in functions:
            if name:
                self.log.append({"kind": "call", "name": name, "parameters": parameters})
                self._run(name, self._parameters(parameters))

    def _ask(self, guard: dict) -> bool:
        name, parameters = guard["guard_func"], guard["guard_param"]
        key = f"{name}({parameters})"
        if self.data["code"].get(name):
            answer = bool(self._run(name, self._parameters(parameters)))
        elif key in self.answers or name in self.answers:
            answer = bool(self.answers.get(key, self.answers.get(name)))
        else:
            answer = bool(self.host(name, self._parameters(parameters))) if self.host else False
        self.log.append({"kind": "guard", "name": name, "parameters": parameters, "answer": answer})
        return answer

    def _go(self, guard: dict) -> bool:
        """Runs a branch; whether it ends the handler."""
        self._act(guard["funcs"])
        if not guard["target"]:
            self.last = guard.get("transition", "") or self.last          # one that leads back to its own state
            self.taken.add(guard.get("transition", ""))
            return False
        title = guard["target_title"]
        if guard.get("target_type") == "call":
            result = self._run(title, self._parameters(guard.get("target_params", "")))
            self.log.append({"kind": "call", "name": title, "parameters": guard.get("target_params", "")})
            name = re.sub(r"^\w*_STATE_", "", str(getattr(result, "name", result)))
            title = next((t for t in self.titles if t == name or t.upper() == name), "")
            if not title:
                raise SimulationError(f"{guard['target_title']}() has to return a state, not {result}")
        if title not in self.titles:
            raise SimulationError(f"{title} has no initial state inside")
        self.current, self.last = self.titles[title], guard.get("transition", "")
        self.taken.add(self.last)
        self.log.append({"kind": "state", "name": title, "transition": self.last})
        return True

    # the machine ------------------------------------------------------------------------------------
    @property
    def signals(self) -> list[str]:
        return list(self.data["user_signals"])

    @property
    def guards(self) -> list[str]:
        """The guards that need an answer: those without a body."""
        found = {f"{g['guard_func']}({g['guard_param']})" for s in self.data["states"].values()
                 for g in [*s["guards"].values(), *(g for x in s["signals"].values() for g in x["guards"].values())]
                 if g["guard_func"] and not self.data["code"].get(g["guard_func"])}
        return sorted(found)

    def active(self) -> list[str]:
        """The ids of the states it is in: the leaf first, then those around it."""
        out, at = [], self.current
        while at and at != "__top__":
            out.append(at)
            at = self.model["states"][at]["parent"]
        return out

    def start(self) -> None:
        self.steps = 0
        self.history = [{"signal": "", "answers": dict(self.answers)}]
        begin = self.data["states"]["__top__"]["sys_signals"]["init"]
        self._go({**begin, "target": True, "target_type": ""})

    def send(self, signal: str) -> bool:
        """Handles one event to its end; whether the machine knows it in its present state."""
        if not self.current:
            raise SimulationError("the machine has not been started")
        self.steps, self.last = 0, ""
        self.history.append({"signal": signal, "answers": dict(self.answers)})
        self.log.append({"kind": "signal", "name": signal})
        state = self.data["states"][self.current]
        known = state["signals"].get(signal)
        for key, guard in (known or {"guards": {}})["guards"].items():
            if not key or self._ask(guard):
                if self._go(guard):
                    return True
                if key:                                   # a guard that holds ends the branches, even without a transition
                    break
        for guard in state["guards"].values():            # evaluated after every event
            if guard["guard_func"] and self._ask(guard) and self._go(guard):
                return True
        return known is not None

    def ways(self) -> dict[str, str]:
        """The transitions that can be taken from here, with their signals; "" is what is tried after every event."""
        if not self.current:
            return {}
        state = self.data["states"][self.current]
        found = [("", g) for g in state["guards"].values()] + [(s, g) for s, x in state["signals"].items() for g in x["guards"].values()]
        return {g["transition"]: signal for signal, g in found if g.get("transition")}

    def fire(self, transition: str) -> None:
        """Takes one transition, whatever its guard says."""
        signal = self.ways().get(transition)
        if signal is None:
            raise SimulationError("this transition cannot be taken from " + (self.data["states"][self.current]["title"] if self.current else "here"))
        state = self.data["states"][self.current]
        self.steps, self.last = 0, ""
        self.history.append({"signal": signal, "answers": dict(self.answers), "transition": transition})
        self.log.append({"kind": "signal", "name": signal or "-", "forced": True})
        guards = state["signals"][signal]["guards"] if signal else state["guards"]
        self._go(next(g for g in guards.values() if g.get("transition") == transition))

    def enabled(self) -> list[str]:
        """The signals that the present state handles."""
        return sorted(self.data["states"][self.current]["signals"]) if self.current else []

    def view(self) -> dict[str, Any]:
        state = self.data["states"].get(self.current, {})
        return {"active": self.active(), "state": state.get("title", ""), "transition": self.last, "signals": self.signals,
                "enabled": self.enabled(), "ways": self.ways(), "guards": self.guards, "answers": self.answers,
                "variables": {k: _plain(v) for k, v in self.variables.items()}, "log": self.log[-200:]}


def _plain(value: Any) -> Any:
    return value if isinstance(value, (bool, int, float, str)) else str(value)


def _text(value: Any) -> str:
    return f'"{value}"' if isinstance(value, str) else str(value)
