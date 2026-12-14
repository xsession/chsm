"""QModel-1: the tree of a .qmodel file, its rules and its one way to be written."""
from __future__ import annotations

import re
import xml.parsers.expat
from dataclasses import dataclass, field
from typing import Iterator

NAME = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
BLOCKS = {"doc", "entry", "exit", "guard", "action", "code", "text"}
# children of every element, in their order; those of one inner list stay in the order of the file
ORDER: dict[str, list] = {
    "model": ["doc", "package", "file"],
    "package": ["doc", "trace", "attribute", "operation", ["class", "package"]],
    "class": ["doc", "trace", "attribute", "operation", "statechart"],
    "attribute": ["doc", "trace", "code"], "operation": ["doc", "trace", "param", "code"], "param": [], "trace": [],
    "statechart": ["doc", "initial", "state"],
    "state": ["doc", "trace", "entry", "exit", "initial", "history", "tran"],
    "initial": ["action"], "history": ["action"],
    "tran": ["doc", "trace", "action", "choice", "else"],
    "choice": ["guard", "action", "choice", "else"], "else": ["action", "choice", "else"],
    "file": ["doc", "text"],
}
ONCE = {"doc", "entry", "exit", "guard", "action", "code", "text", "initial", "history", "statechart", "else"}
# attributes in the order they are written; "!" marks those that must be there
ATTRS = {"model": "format! framework!", "package": "name!", "class": "name! super", "attribute": "name! type! visibility! modifiers",
         "operation": "name! type! visibility! modifiers", "param": "name! type!", "trace": "ref!", "state": "name! super",
         "initial": "target!", "history": "type! target!", "tran": "trig! target via", "choice": "target via",
         "else": "target via", "file": "path!", "statechart": ""}
VALUES = {"framework": {"qpc", "qpcpp"}, "visibility": {"public", "protected", "private"}, "via": {"history"}}
OUTER = {"model", "package", "class", "operation", "statechart", "state", "file"}        # written at the left edge
SPACED = {"package", "class", "attribute", "operation", "statechart", "state", "file"}   # with an empty line before


class ModelError(ValueError):
    """The text is not a model; the message says where."""


@dataclass
class Problem:
    line: int
    message: str
    error: bool = True
    node: int | None = None


@dataclass(eq=False)
class Node:
    tag: str
    attrs: dict[str, str] = field(default_factory=dict)
    children: list["Node"] = field(default_factory=list)
    text: str = ""                                        # the lines of a block
    line: int = 0
    parent: "Node | None" = None
    cdata: int = 0
    loose: bool = False                                   # a block with text outside of CDATA
    id: int = -1

    def all(self, *tags: str) -> list["Node"]:
        return [c for c in self.children if c.tag in tags]

    def one(self, tag: str) -> "Node | None":
        return next((c for c in self.children if c.tag == tag), None)

    def block(self, tag: str) -> str:
        child = self.one(tag)
        return child.text if child else ""

    def get(self, name: str) -> str:
        return self.attrs.get(name, "")

    def walk(self) -> Iterator["Node"]:
        yield self
        for child in self.children:
            yield from child.walk()

    def up(self, tag: str) -> "Node | None":
        node: Node | None = self
        while node is not None and node.tag != tag:
            node = node.parent
        return node

    def add(self, child: "Node", after: "Node | None" = None) -> "Node":
        """Puts a child at its place: after a sibling, else behind the others that come before its kind."""
        child.parent = self
        if after is not None:
            self.children.insert(self.children.index(after) + 1, child)
            return child
        rank = {tag: i for i, entry in enumerate(ORDER[self.tag]) for tag in ([entry] if isinstance(entry, str) else entry)}
        at = len(self.children)
        while at and rank.get(self.children[at - 1].tag, 99) > rank.get(child.tag, 99):
            at -= 1
        self.children.insert(at, child)
        return child

    def put(self, tag: str, text: str) -> None:
        """Sets a block; an empty text removes it."""
        child, text = self.one(tag), text.strip("\n").rstrip()
        if "]]>" in text:
            raise ModelError("]]> cannot be part of a text here; write ] ]>")
        if not text:
            if child:
                self.children.remove(child)
        elif child:
            child.text = text
        else:
            self.add(Node(tag, text=text))


class Model:
    """A parsed file: ``root`` and its nodes, each with an ``id`` (its place in the text)."""

    def __init__(self, root: Node):
        self.root = root
        self.number()

    def number(self) -> None:
        self.nodes = list(self.root.walk())
        for i, node in enumerate(self.nodes):
            node.id = i

    def node(self, number: int) -> Node:
        if not 0 <= int(number) < len(self.nodes):
            raise ModelError("that element is no longer there")
        return self.nodes[int(number)]

    def classes(self) -> list[Node]:
        return [n for n in self.nodes if n.tag == "class"]

    def charts(self) -> list[Node]:
        return [c for c in self.classes() if c.one("statechart")]

    def chart(self, name: str | None = None) -> Node:
        """The class with that name, or the first one with a state machine."""
        for node in self.charts():
            if not name or node.get("name") == name:
                return node
        raise ModelError(f"no class {name} with a state machine" if name else "the file has no state machine")


def _block_text(raw: str) -> str:
    lines = raw.replace("\r\n", "\n").split("\n")
    if len(lines) > 1 and not lines[0].strip():
        lines = lines[1:]
    if len(lines) > 1 and not lines[-1].strip():
        lines = lines[:-1]
    return "\n".join(line.rstrip() for line in lines) if "".join(lines).strip() else ""


def parse(text: str) -> Model:
    """The model of a text. Raises ModelError where it cannot be read; ``check`` finds the rest."""
    parser = xml.parsers.expat.ParserCreate()
    stack: list[Node] = []
    roots: list[Node] = []

    def fail(message: str) -> None:
        raise ModelError(f"line {parser.CurrentLineNumber}: {message}")

    def start(tag: str, attrs: dict[str, str]) -> None:
        if stack and stack[-1].tag in BLOCKS:
            fail(f"<{tag}> inside the text of <{stack[-1].tag}>; put the text into <![CDATA[ ... ]]>")
        node = Node(tag, dict(attrs), line=parser.CurrentLineNumber, parent=stack[-1] if stack else None)
        (stack[-1].children if stack else roots).append(node)
        stack.append(node)

    def data(chars: str) -> None:
        node = stack[-1]
        if node.tag in BLOCKS:
            node.text += chars
            node.loose |= bool(chars.strip()) and not node.cdata % 2
        elif chars.strip():
            fail(f"text in <{node.tag}>, which holds elements only")

    def section() -> None:
        if stack[-1].tag not in BLOCKS:
            fail(f"CDATA in <{stack[-1].tag}>")
        stack[-1].cdata += 1

    def end(_tag: str) -> None:
        node = stack.pop()
        node.text = _block_text(node.text) if node.tag in BLOCKS else ""

    parser.StartElementHandler, parser.EndElementHandler, parser.CharacterDataHandler = start, end, data
    parser.StartCdataSectionHandler = parser.EndCdataSectionHandler = section
    parser.CommentHandler = lambda _text: fail("comments are not part of the format; use <doc>")
    parser.StartDoctypeDeclHandler = lambda *_: fail("no DOCTYPE in a model")
    parser.ProcessingInstructionHandler = lambda *_: fail("no processing instructions in a model")
    parser.buffer_text = True
    try:
        parser.Parse(text.encode("utf-8") if not text.lstrip().startswith("<?xml") else text.lstrip().encode("utf-8"), True)
    except xml.parsers.expat.ExpatError as error:
        raise ModelError(f"line {error.lineno}: {xml.parsers.expat.errors.messages[error.code]}") from error
    if roots[0].tag != "model":
        raise ModelError(f"line {roots[0].line}: a model starts with <model>, not <{roots[0].tag}>")
    return Model(roots[0])


# -- writing --------------------------------------------------------------------------------------
def _tag(node: Node) -> str:
    order = [a.rstrip("!") for a in ATTRS.get(node.tag, "").split()]
    names = [a for a in order if a in node.attrs] + [a for a in node.attrs if a not in order]
    quoted = {a: (", ".join(p.strip() for p in node.attrs[a].split(",")) if a == "trig" else node.attrs[a])
              .replace("&", "&amp;").replace("<", "&lt;").replace('"', "&quot;") for a in names}
    return f"<{node.tag}" + "".join(f' {a}="{quoted[a]}"' for a in names)


def _sorted(node: Node) -> list[Node]:
    order = ORDER.get(node.tag, [])
    rank = {tag: i for i, entry in enumerate(order) for tag in ([entry] if isinstance(entry, str) else entry)}
    return sorted(node.children, key=lambda c: rank.get(c.tag, 99))


def _write(node: Node, out: list[str]) -> None:
    if node.tag in SPACED and node.parent is not None:
        out.append("")
    indent = "" if node.tag in OUTER else "    "
    if node.tag in BLOCKS:
        out.append(f"{indent}<{node.tag}><![CDATA[")
        out.extend(node.text.split("\n") if node.text else [])
        out.append(f"{indent}]]></{node.tag}>")
    elif not node.children:
        out.append(f"{indent}{_tag(node)}/>")
    else:
        out.append(f"{indent}{_tag(node)}>")
        for child in _sorted(node):
            _write(child, out)
        if node.tag == "model":
            out.append("")
        out.append(f"{indent}</{node.tag}>")


def write(model: Model) -> str:
    """The canonical text: the same model always gives the same lines."""
    out = ['<?xml version="1.0" encoding="UTF-8"?>']
    _write(model.root, out)
    return "\n".join(out) + "\n"


# -- rules ----------------------------------------------------------------------------------------
def _triggers(tran: Node) -> list[str]:
    return [t.strip() for t in tran.get("trig").split(",")]


def supers(states: dict[str, Node], name: str) -> list[str]:
    """The superstates of a state, the nearest first; stops at a cycle."""
    out: list[str] = []
    while name in states and (name := states[name].get("super")) and name not in out:
        out.append(name)
    return out


def check(model: Model) -> list[Problem]:
    """Everything that is wrong, in the order of the lines."""
    found: list[Problem] = []

    def say(node: Node, message: str, error: bool = True) -> None:
        found.append(Problem(node.line, message, error, node.id))

    if model.root.get("format") != "qmodel-1":
        say(model.root, 'the format must be "qmodel-1"')
    for node in model.nodes:
        if node.tag not in ORDER and node.tag not in BLOCKS:
            say(node, f"unknown element <{node.tag}>")
            continue
        allowed = {t for entry in ORDER.get(node.tag, []) for t in ([entry] if isinstance(entry, str) else entry)}
        for child in node.children:
            if (child.tag in ORDER or child.tag in BLOCKS) and child.tag not in allowed:
                say(child, f"<{child.tag}> cannot stand in <{node.tag}>")
        for tag in ONCE:
            for extra in node.all(tag)[1:]:
                say(extra, f"more than one <{tag}>")
        known = ATTRS.get(node.tag, "").split()
        for name in known:
            if name.endswith("!") and not node.get(name[:-1]):
                say(node, f"<{node.tag}> needs {name[:-1]}=")
        for name, value in node.attrs.items():
            if name not in [k.rstrip("!") for k in known]:
                say(node, f"<{node.tag}> has no attribute {name}")
            elif name in VALUES and value not in VALUES[name]:
                say(node, f'{name}="{value}": one of {", ".join(sorted(VALUES[name]))}')
            elif name in ("name", "super", "target") and value and not NAME.fullmatch(value):
                say(node, f'{name}="{value}" is not a name')
            elif name == "type" and node.tag == "history" and value not in ("shallow", "deep"):
                say(node, 'a history is "shallow" or "deep"')
        if node.tag in BLOCKS and node.loose:
            say(node, f"the text of <{node.tag}> is not in a CDATA section", error=False)
    _unique(model.classes(), "class", say)
    for holder in [n for n in model.nodes if n.tag in ("class", "package", "model")]:
        _unique(holder.all("attribute", "operation"), "member", say)
        _unique(holder.all("package"), "package", say)
    owners = {s.get("name"): c for c in model.charts() for s in c.one("statechart").all("state")}  # type: ignore[union-attr]
    for node in model.charts():
        _machine(node, owners, say)
    return sorted(found, key=lambda p: (p.line, not p.error))


def _unique(nodes: list[Node], what: str, say) -> None:
    seen: set[str] = set()
    for node in nodes:
        if node.get("name") in seen:
            say(node, f"second {what} {node.get('name')}")
        seen.add(node.get("name"))


def _machine(owner: Node, owners: dict[str, Node], say) -> None:
    chart = owner.one("statechart")
    assert chart is not None
    nodes = chart.all("state")
    _unique(nodes, "state", say)
    states = {s.get("name"): s for s in nodes}
    reached: set[str] = set()

    def known(node: Node, name: str, what: str) -> bool:
        if name in states:
            return True
        say(node, f"{what} {name} is in another state machine" if name in owners else f"unknown {what} {name}")
        return False

    def within(node: Node, inside: str, what: str) -> None:
        if known(node, node.get("target"), "target state") and inside and inside not in supers(states, node.get("target")):
            say(node, f"{what} of {inside} must lead to one of its substates, not to {node.get('target')}")

    def arrow(node: Node) -> None:
        target = node.get("target")
        if node.get("via") and not target:
            say(node, "via= without a target")
        if target and known(node, target, "target state"):
            reached.add(target)
            if node.get("via") == "history" and not states[target].one("history"):
                say(node, f"{target} has no history")

    if not chart.one("initial"):
        say(chart, "a state machine needs one <initial>")
    else:
        within(chart.one("initial"), "", "")                                                 # type: ignore[arg-type]
        reached.add(chart.one("initial").get("target"))                                      # type: ignore[union-attr]
    for state in nodes:
        name, parent = state.get("name"), state.get("super")
        if parent and known(state, parent, "superstate"):
            chain, at = [name], parent
            while at and at not in chain:
                chain.append(at)
                at = states[at].get("super") if at in states else ""
            if at == name:
                say(state, f"superstates in a circle: {' > '.join([*chain, name])}")
        composite = any(s.get("super") == name for s in nodes)
        for tag, what in (("initial", "the initial transition"), ("history", "the history")):
            mark = state.one(tag)
            if mark:
                if not composite:
                    say(mark, f"{what} of {name}, which has no substates")
                else:
                    within(mark, name, what)
                reached.add(mark.get("target"))
        seen: dict[str, Node] = {}
        for tran in state.all("tran"):
            for trigger in _triggers(tran):
                if not NAME.fullmatch(trigger):
                    say(tran, f'trigger "{trigger}" is not a name')
                elif trigger in seen:
                    say(tran, f"trigger {trigger} a second time in {name}; use choices in one transition")
                seen[trigger] = tran
            if "CATCH_ALL" in _triggers(tran) and len(_triggers(tran)) > 1:
                say(tran, "CATCH_ALL stands alone")
            for node in tran.walk():
                if node.tag not in ("tran", "choice", "else"):
                    continue
                branches = node.all("choice", "else")
                arrow(node)
                if branches and node.get("target"):
                    say(node, "with choices it has no target of its own" if node is tran else "a branch leads to a target or to more choices, not to both")
                if node.tag == "choice" and not node.block("guard").strip():
                    say(node, "a choice needs its guard")
                if node.one("else") and not node.all("choice"):
                    say(node.one("else"), "<else> without a <choice>")                        # type: ignore[arg-type]
                if node.one("else") and branches[-1].tag != "else":
                    say(node.one("else"), "<else> must be last")                              # type: ignore[arg-type]
    for state in nodes:
        name = state.get("name")
        if not any(r == name or name in supers(states, r) for r in reached):
            say(state, f"{name} is never entered", error=False)
    order = tree_order(nodes)
    if [s.get("name") for s in order] != [s.get("name") for s in nodes] and len(order) == len(nodes):
        wrong = next(s for s, t in zip(nodes, order) if s is not t)
        say(wrong, f"{wrong.get('name')} does not stand behind its superstate and that one's earlier substates", error=False)


def tree_order(states: list[Node]) -> list[Node]:
    """The states as an outline: every state followed by its substates."""
    names = {s.get("name") for s in states}
    out: list[Node] = []

    def visit(parent: str) -> None:
        for state in states:
            if (state.get("super") if state.get("super") in names else "") == parent and state not in out:
                out.append(state)
                visit(state.get("name"))
    visit("")
    return out
