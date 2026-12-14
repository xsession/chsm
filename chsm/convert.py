"""QModel-1 (``.qmodel``, the text format of Quantum Leaps' AI Statechart) to a drawing and back.

QModel has C in its actions and guards, CHSM calls functions there. An action becomes a function of the drawing with that
C as its body; choices become guards.
"""
from __future__ import annotations

import re

from . import drawing, edit, layout, qmodel
from .project import identifier, machine, split


def _me(code: str) -> str:
    return re.sub(r"\bme\b", "self", code).strip("\n")


class _Reader:
    def __init__(self, text: str, name: str | None):
        source = qmodel.parse(text)
        self.owner = source.chart(name)
        self.model = drawing.empty()
        self.warnings = [f"line {p.line}: {p.message}" for p in qmodel.check(source) if p.error]
        self.ids = {"": "__top__"}
        for operation in self.owner.all("operation"):
            if operation.block("code") and operation.get("name") not in ("ctor", "init"):
                head = ", ".join(f"{p.get('type')} {p.get('name')}" for p in operation.all("param"))
                self.model["code"][operation.get("name")] = (f"({head})\n" if head else "") + _me(operation.block("code"))
        self.model["variables"] = "\n".join(
            f"{a.get('type')} {a.get('name')};" + (f"  // {' '.join(a.block('doc').split())}" if a.block("doc") else "") for a in self.owner.all("attribute"))

    def function(self, name: str, code: str) -> str:
        """The call for a piece of C; pieces that are equal share a function."""
        code = _me(code)
        if not re.sub(r"//.*", "", code).strip():
            return ""
        direct = re.fullmatch(r"\s*(?:return\s+)?(\w+)\(\s*self\s*(?:,\s*(.*))?\)\s*;\s*", code)
        if direct and direct[1] in self.model["code"]:
            return f"{direct[1]}({direct[2] or ''})"
        for known, body in self.model["code"].items():
            if body == code:
                return f"{known}()"
        free, number = name, 2
        while free in self.model["code"]:
            free, number = f"{name}_{number}", number + 1
        self.model["code"][free] = code
        return f"{free}()"

    @staticmethod
    def label(signal: str, guard: str, calls: list[str]) -> str:
        calls = [c for c in calls if c]
        actions = "" if not calls else f"/ {calls[0]}" if len(calls) == 1 else "/ {" + "; ".join(calls) + "}"
        return " ".join(p for p in (signal, f"[{guard}]" if guard else "", actions) if p)

    def target(self, node) -> str:
        if node.get("via") == "history":
            self.warnings.append(f"line {node.line}: the history of {node.get('target')} becomes its initial state; "
                                 "use a function that chooses the state, like s_history(), to go back")
        return node.get("target")

    def branches(self, node, name: str, taken: list[str], conditions: list[str]):
        """Every way through the choices: (guard expression, calls, target or None)."""
        action = self.function(f"{name}_act", node.block("action"))
        calls = [*taken, *([action] if action else [])]
        choices = node.all("choice", "else")
        if not choices:
            yield conditions, calls, self.target(node) or None
            return
        if action and not conditions:                     # a line without a guard runs before those with one
            yield [], calls, None
            calls = []
        elif action:
            self.warnings.append(f"line {node.line}: the action of {name} now runs after its guards, not before them")
        before: list[str] = []
        for i, choice in enumerate(choices, 1):
            expression = re.sub(r"\s*\n\s*", " ", re.sub(r"//.*", "", _me(choice.block("guard")))).strip()
            mine = [*conditions, *(f"!({b})" for b in before), *([f"({expression})"] if expression else [])]
            yield from self.branches(choice, f"{name}_{i}", calls, mine)
            if expression:
                before.append(expression)
        if choices[-1].tag != "else" and calls:           # nothing fits: the action was still done
            yield [*conditions, *(f"!({b})" for b in before)], calls, None

    def run(self) -> tuple[dict, list[str]]:
        chart, links = self.owner.one("statechart"), []
        model = self.model
        for node in qmodel.tree_order(chart.all("state")):
            name, parent = node.get("name"), self.ids[node.get("super")]
            key = self.ids[name] = f"state_{len(self.ids) - 1}"
            text = [f"{tag}/ {call}" for tag in ("entry", "exit") if (call := self.function(f"{name}_{tag}", node.block(tag)))]
            if node.one("history"):
                self.warnings.append(f"line {node.one('history').line}: {name} has a history, which CHSM does not draw")
            for transition in node.all("tran"):
                for signal in [t.strip() for t in transition.get("trig").split(",")]:
                    if signal == "CATCH_ALL":
                        self.warnings.append(f"line {transition.line}: CATCH_ALL of {name} is left out")
                        continue
                    for conditions, calls, target in self.branches(transition, f"{name}_{signal}", [], []):
                        guard = self.function(f"{name}_{signal}_if", f"return {' && '.join(conditions)};") if conditions else ""
                        label = self.label(signal, guard, calls)
                        if target:
                            links.append((name, target, label))
                        elif calls:
                            text.append(label)
            model["states"][key] = {"pos": [0, 0], "size": [10, 6], "title": name, "text": text, "connectors": [], "parent": parent, "children": [], "type": "normal"}
            model["states"][parent]["children"].append(key)
            if node.one("initial"):
                links.append((f"*{name}", node.one("initial").get("target"), self.label("", "", [self.function(f"{name}_init", node.one("initial").block("action"))])))
        first = chart.one("initial")
        links.append(("*", first.get("target"), self.label("", "", [self.function("start", first.block("action"))])))
        for start, end, label in links:
            if start[0] == "*":
                self.begin(start[1:], end, label)
            else:
                edit._link(model, self.ids[start], self.ids[end], label)
        layout.arrange(model)
        return model, self.warnings

    def begin(self, parent: str, end: str, label: str) -> None:
        """An initial transition. In CHSM it leads to a direct substate; a deeper target goes there step by step."""
        model, inside = self.model, self.ids[parent]
        chain = [self.ids[end], *layout.above(model, self.ids[end])]
        step = next(c for c in chain if model["states"][c]["parent"] == inside)
        if step != self.ids[end]:
            self.warnings.append(f"the initial transition of {parent or 'the machine'} to {end} goes to {model['states'][step]['title']} and its own initial states")
        mark = f"istate_{len([k for k in model['states'] if k.startswith('istate_')])}"
        model["states"][mark] = {"pos": [0, 0], "size": [2, 2], "title": mark, "text": [], "connectors": [], "parent": inside, "children": [], "type": "initial"}
        model["states"][inside]["children"].append(mark)
        edit._link(model, mark, step, label)


def from_qmodel(text: str, name: str | None = None) -> tuple[dict, list[str]]:
    """The drawing of a class, and what could not be kept as it was."""
    return _Reader(text, name).run()


def to_qmodel(model: dict, name: str) -> str:
    """A drawing as QModel-1 for QP/C. Functions become operations; those without a body stay declared."""
    from .hsm.parser import Parser

    data, name = machine(model), identifier(name)
    root = qmodel.Node("model", {"format": "qmodel-1", "framework": "qpc"})
    owner = root.add(qmodel.Node("package", {"name": name})).add(qmodel.Node("class", {"name": name[:1].upper() + name[1:], "super": "QHsm"}))
    back = lambda code: re.sub(r"\bself\b", "me", code)                                     # noqa: E731
    for line in (model.get("variables") or "").splitlines():
        found = re.fullmatch(r"\s*([A-Za-z_][\w\s*]*?)\s*([A-Za-z_]\w*)\s*(?:=\s*[^;]+)?;?\s*(?://\s*(.*))?", line)
        if found:
            owner.add(qmodel.Node("attribute", {"name": found[2], "type": found[1], "visibility": "public"})).put("doc", found[3] or "")
    for kind, names in (("void", data["functions"]), ("bool", data["guards"])):
        for function in names:
            operation = owner.add(qmodel.Node("operation", {"name": function, "type": kind, "visibility": "public"}))
            for argument in data["arguments"].get(function, []):
                type_, _, parameter = argument.rpartition(" ")
                operation.add(qmodel.Node("param", {"name": parameter.lstrip("*"), "type": type_ + "*" * parameter.count("*")}))
            operation.put("code", back(data["code"].get(function, "return false;" if kind == "bool" else "")))
    chart = owner.add(qmodel.Node("statechart"))
    states = model["states"]

    def call(function: tuple[str, str]) -> str:
        return f"{function[0]}({', '.join(['me', *map(back, split(function[1]))])})"

    def calls(guard: dict) -> str:
        return "\n".join(f"{call(f)};" for f in guard["funcs"] if f[0])

    def outgoing(key: str):
        for connector in states[key]["connectors"]:
            if model["connectors"][connector]["dir"] == "out":
                transition = model["transitions"][model["connectors"][connector]["transition"]]
                yield transition["label"], states[model["connectors"][transition["end"]]["parent"]]["title"]

    def initial(parent: str, node: qmodel.Node) -> None:
        mark = edit._initial(model, parent)
        for label, target in outgoing(mark) if mark else ():
            entry = node.add(qmodel.Node("initial", {"target": target}))
            entry.put("action", "\n".join(calls(g) for s in Parser().parse(label, initial=True) for g in s["guards"].values()))

    def visit(parent: str) -> None:
        for key in edit._normal(model, parent):
            state, branches = states[key], {}
            node = chart.add(qmodel.Node("state", {"name": state["title"], **({"super": states[parent]["title"]} if parent != "__top__" else {})}))
            for label, target in [("\n".join(state["text"]), ""), *outgoing(key)]:
                for signal in Parser().parse(label):
                    for guard in signal["guards"].values():
                        if signal["name"] in ("entry", "exit"):
                            node.put(signal["name"], calls(guard))
                        elif signal["name"] == "init":
                            continue
                        elif not signal["name"]:
                            raise drawing.DrawingError(f"{state['title']}: a transition without a signal has no counterpart in QModel")
                        else:
                            branches.setdefault(signal["name"], []).append((guard, target))
            initial(key, node)
            for signal, ways in branches.items():
                transition = node.add(qmodel.Node("tran", {"trig": signal}), node.all("tran")[-1] if node.all("tran") else None)
                ways.sort(key=lambda w: not w[0]["guard_func"])
                if not ways[0][0]["guard_func"]:
                    transition.put("action", calls(ways[0][0]))
                    if ways[0][1]:
                        transition.attrs["target"] = ways[0][1]
                    continue
                last = None
                for guard, target in ways:
                    branch = qmodel.Node("choice" if guard["guard_func"] else "else", {"target": target} if target else {})
                    last = transition.add(branch, last)
                    if guard["guard_func"]:
                        branch.put("guard", call((guard["guard_func"], guard["guard_param"])))
                    branch.put("action", calls(guard))
            visit(key)

    initial("__top__", chart)
    visit("__top__")
    return qmodel.write(qmodel.Model(root))
