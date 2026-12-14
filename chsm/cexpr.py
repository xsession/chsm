"""The C of guards and actions: statements and expressions over the attributes of a machine, run without a compiler.

Integers have the width of their type, calls go to the host. No pointers beyond ``me->`` and ``&me->x``, no arrays.
"""
from __future__ import annotations

import math
import re
from dataclasses import dataclass
from functools import lru_cache
from typing import Any, Callable

TYPES: dict[str, tuple[int, bool]] = {                    # bits, signed; of a 32-bit microcontroller
    "char": (8, True), "short": (16, True), "int": (32, True), "long": (32, True), "unsigned": (32, False), "signed": (32, True),
    **{f"{'' if s else 'u'}int{{{w}}}_t".replace("{", "").replace("}", ""): (w, s) for w in (8, 16, 32, 64) for s in (True, False)},
    **{f"{'' if s else 'u'}int_{kind}{w}_t": (w, s) for kind in ("fast", "least") for w in (8, 16, 32) for s in (True, False)},
    "size_t": (32, False), "uint_t": (32, False), "QTimeEvtCtr": (32, False), "QSignal": (16, False), "enum_t": (32, True)}
FLOATS = {"float", "double"}
BOOLS = {"bool", "_Bool"}
_WORDS = {"const", "static", "volatile", "register", "struct", "enum", "unsigned", "signed"}
_TOKEN = re.compile(r"""\s+|//[^\n]*|/\*.*?\*/|(?P<num>0[xX][0-9a-fA-F]+[uUlL]*|(?:\d+\.\d*|\.\d+|\d+)(?:[eE][-+]?\d+)?[uUlLfF]*)
  |(?P<name>[A-Za-z_]\w*)|(?P<str>"(?:\\.|[^"\\])*")|(?P<char>'(?:\\.|[^'\\])')
  |(?P<op>->|\+\+|--|<<=|>>=|<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&|^]=|[-+*/%&|^~!<>=?:;,.(){}\[\]])""", re.X | re.S)
_LEVELS = [["||"], ["&&"], ["|"], ["^"], ["&"], ["==", "!="], ["<", "<=", ">", ">="], ["<<", ">>"], ["+", "-"], ["*", "/", "%"]]


class CError(ValueError):
    """Something this reader of C does not know, or a mistake in the code."""


class _Return(Exception):
    pass


class _Break(Exception):
    pass


class _Continue(Exception):
    pass


@dataclass(frozen=True)
class Reference:
    """``&me->x``: handed to functions."""
    name: str

    def __str__(self) -> str:
        return f"&me->{self.name}"


def convert(value: Any, ctype: str) -> Any:
    """A value as a variable of that type holds it."""
    words = [w for w in re.findall(r"\w+", ctype) if w not in ("const", "static", "volatile")]
    if "*" in ctype or not isinstance(value, (int, float)):
        return value
    if any(w in BOOLS for w in words):
        return bool(value)
    if any(w in FLOATS for w in words):
        return float(value)
    kind = next((TYPES[w] for w in words if w in TYPES and w not in ("unsigned", "signed")), None) or next((TYPES[w] for w in words if w in TYPES), None)
    if not kind:
        return value
    bits, signed = kind[0], kind[1] and "unsigned" not in words
    if isinstance(value, float) and not math.isfinite(value):
        return 0
    number = int(value) & ((1 << bits) - 1)
    return number - (1 << bits) if signed and number >> (bits - 1) else number


def visible(code: str) -> str:
    """The code without preprocessor lines; what stands in an #if block is left out, as nothing is defined here."""
    out, depth, hidden = [], 0, 0
    for line in code.split("\n"):
        word = re.match(r"\s*#\s*(\w+)\s*(\w*)", line)
        if not word:
            out.append("" if hidden else line)
            continue
        out.append("")
        if word[1] in ("if", "ifdef", "ifndef"):
            depth += 1
            if word[1] != "ifndef" and not hidden:
                hidden = depth
        elif word[1] == "else":
            hidden = 0 if hidden == depth else hidden or depth
        elif word[1] == "endif":
            hidden = 0 if hidden == depth else hidden
            depth -= 1
    return "\n".join(out)


def tokens(code: str) -> list[tuple[str, str]]:
    out, at = [], 0
    code = visible(code)
    while at < len(code):
        m = _TOKEN.match(code, at)
        if not m:
            raise CError(f"cannot read {code[at:at + 20]!r}")
        if m.lastgroup:
            out.append((m.lastgroup, m[0]))
        at = m.end()
    return out + [("end", "")]


class _Parser:
    def __init__(self, code: str):
        self.tokens, self.at = tokens(code), 0

    @property
    def word(self) -> str:
        return self.tokens[self.at][1]

    def take(self, *words: str) -> str:
        if self.word in words and self.tokens[self.at][0] in ("op", "name"):
            self.at += 1
            return self.tokens[self.at - 1][1]
        return ""

    def need(self, word: str) -> None:
        if not self.take(word):
            raise CError(f"{word!r} expected before {self.word!r}" if self.word else f"{word!r} is missing at the end")

    def is_type(self) -> bool:
        kind, word = self.tokens[self.at]
        return kind == "name" and (word in TYPES or word in FLOATS or word in BOOLS or word in _WORDS or word == "void"
                                   or (word.endswith("_t") or word[:1] == "Q") and (self.tokens[self.at + 1][0] == "name" or self.tokens[self.at + 1][1] in (")", "*", "const")))

    def type_name(self) -> str:
        words = []
        while self.is_type() or self.word in ("*", "const"):
            words.append(self.word)
            self.at += 1
            if words[-1] in ("struct", "enum"):
                words.append(self.word)
                self.at += 1
        return " ".join(words)

    # statements
    def program(self) -> list:
        out = []
        while self.tokens[self.at][0] != "end":
            out.append(self.statement())
        return out

    def statement(self) -> Any:
        if self.take(";"):
            return ("none",)
        if self.take("{"):
            out = []
            while not self.take("}"):
                if self.tokens[self.at][0] == "end":
                    raise CError("'}' is missing")
                out.append(self.statement())
            return ("block", out)
        if self.take("if"):
            self.need("(")
            test = self.expression()
            self.need(")")
            then = self.statement()
            return ("if", test, then, self.statement() if self.take("else") else ("none",))
        if self.take("while"):
            self.need("(")
            test = self.expression()
            self.need(")")
            return ("for", ("none",), test, None, self.statement())
        if self.take("do"):
            body = self.statement()
            self.need("while")
            self.need("(")
            test = self.expression()
            self.need(")")
            self.take(";")
            return ("do", test, body)
        if self.take("for"):
            self.need("(")
            first = ("none",) if self.take(";") else self.simple()
            test = None if self.word == ";" else self.expression()
            self.need(";")
            step = None if self.word == ")" else self.expression()
            self.need(")")
            return ("for", first, test, step, self.statement())
        if self.take("switch"):
            self.need("(")
            value = self.expression()
            self.need(")")
            self.need("{")
            body: list = []
            while not self.take("}"):
                if self.take("case"):
                    body.append(("case", self.ternary()))
                    self.need(":")
                elif self.take("default"):
                    body.append(("case", None))
                    self.need(":")
                elif self.tokens[self.at][0] == "end":
                    raise CError("'}' is missing")
                else:
                    body.append(self.statement())
            return ("switch", value, body)
        for word in ("break", "continue"):
            if self.take(word):
                self.need(";")
                return (word,)
        if self.take("return"):
            value = None if self.word == ";" else self.expression()
            self.need(";")
            return ("return", value)
        return self.simple()

    def simple(self) -> Any:
        if self.is_type():
            ctype, out = self.type_name(), []
            while True:
                kind, name = self.tokens[self.at]
                if kind != "name":
                    raise CError(f"a name expected before {name!r}")
                self.at += 1
                out.append(("declare", ctype, name, self.assignment() if self.take("=") else None))
                if not self.take(","):
                    break
            self.need(";")
            return ("block", out) if len(out) != 1 else out[0]
        value = self.expression()
        if self.tokens[self.at][0] != "end":              # the last one may go without its semicolon, as in a drawing
            self.need(";")
        return ("do it", value)

    # expressions
    def expression(self) -> Any:
        value = self.assignment()
        while self.take(","):
            value = ("comma", value, self.assignment())
        return value

    def assignment(self) -> Any:
        left = self.ternary()
        op = self.take("=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=")
        if not op:
            return left
        if left[0] not in ("me", "name"):
            raise CError("only an attribute or a variable can be assigned")
        right = self.assignment()
        return ("assign", left, right if op == "=" else ("binary", op[:-1], left, right))

    def ternary(self) -> Any:
        test = self.binary(0)
        if not self.take("?"):
            return test
        yes = self.expression()
        self.need(":")
        return ("if else", test, yes, self.ternary())

    def binary(self, level: int) -> Any:
        if level == len(_LEVELS):
            return self.unary()
        left = self.binary(level + 1)
        while op := self.take(*_LEVELS[level]):
            left = ("binary", op, left, self.binary(level + 1))
        return left

    def unary(self) -> Any:
        if op := self.take("++", "--"):
            target = self.unary()
            return ("assign", target, ("binary", op[0], target, ("value", 1)))
        if op := self.take("-", "+", "!", "~"):
            return ("unary", op, self.unary())
        if self.take("&"):
            target = self.unary()
            return ("value", Reference(target[1])) if target[0] == "me" else ("value", Reference(str(target[1])))
        if self.take("*"):
            return self.unary()
        if self.take("sizeof"):
            self.unary()
            return ("value", 4)
        if self.word == "(":
            self.at += 1
            if self.is_type():
                ctype = self.type_name()
                self.need(")")
                return ("cast", ctype, self.unary())
            value = self.expression()
            self.need(")")
            return self.postfix(value)
        return self.postfix(self.primary())

    def primary(self) -> Any:
        kind, word = self.tokens[self.at]
        self.at += 1
        if kind == "num":
            text = word.rstrip("uUlL")
            if text[:2].lower() == "0x":
                return ("value", int(text, 16))
            text = text.rstrip("fF")
            return ("value", float(text) if re.search(r"[.eE]", text) else int(text, 8 if len(text) > 1 and text[0] == "0" else 10))
        if kind == "str":
            return ("value", word[1:-1].encode().decode("unicode_escape"))
        if kind == "char":
            return ("value", ord(word[1:-1].encode().decode("unicode_escape")))
        if kind == "name":
            return ("name", word)
        raise CError(f"a value expected before {word!r}" if word else "the code ends in the middle")

    def postfix(self, value: Any) -> Any:
        while True:
            if op := self.take("->", "."):
                kind, name = self.tokens[self.at]
                if kind != "name":
                    raise CError(f"a name expected after {op}")
                self.at += 1
                value = ("me", name) if value == ("name", "me") else ("member", value, name)
            elif self.take("("):
                arguments = []
                while not self.take(")"):
                    arguments.append(self.assignment())
                    if self.word != ")":
                        self.need(",")
                if value[0] == "name":
                    value = ("call", value[1], arguments)
                elif value[0] in ("me", "member"):
                    value = ("call", value[-1], arguments)
                else:
                    raise CError("only a named function can be called")
            elif op := self.take("++", "--"):
                value = ("after", value, op[0])
            else:
                return value


@lru_cache(maxsize=2048)
def statements(code: str) -> tuple:
    return tuple(_Parser(code).program())


@lru_cache(maxsize=2048)
def expression(code: str) -> tuple:
    parser = _Parser(code)
    value = parser.expression()
    if parser.tokens[parser.at][0] != "end":
        raise CError(f"{parser.word!r} is too much")
    return value


def brief(code: str) -> str:
    """What a drawing shows of some code: its leading comment, else its first line."""
    lines = [line.strip() for line in code.strip().split("\n") if line.strip()]
    if not lines:
        return ""
    note = re.match(r"//+\s*(.+)|/\*+\s*(.*?)\s*\*/", lines[0])
    if note and (note[1] or note[2]):
        return (note[1] or note[2]).strip()
    return lines[0] + (" ..." if len(lines) > 1 else "")


def bare(code: str) -> str:
    """The code without comments."""
    return re.sub(r'("(?:\\.|[^"\\])*")|//[^\n]*|/\*.*?\*/', lambda m: m[1] or "", code, flags=re.S).strip()


class Scope:
    """Runs code over ``me`` (attributes) and ``names`` (constants); ``call(name, arguments)`` does the rest."""

    def __init__(self, me: dict[str, Any], types: dict[str, str], names: dict[str, Any], call: Callable[[str, list], Any]):
        self.me, self.types, self.names, self.call = me, types, names, call
        self.locals: list[tuple[dict[str, Any], dict[str, str]]] = []
        self.steps = 0

    def value(self, code: str) -> Any:
        self.steps = 0
        return self.get(expression(code))

    def run(self, code: str, arguments: dict[str, Any] | None = None) -> Any:
        self.steps = 0
        self.locals.append((dict(arguments or {}), {}))
        try:
            for statement in statements(code):
                self.do(statement)
        except _Return as result:
            return result.args[0]
        finally:
            self.locals.pop()
        return 0

    def do(self, node: Any) -> None:
        self.steps += 1
        if self.steps > 200000:
            raise CError("this code does not come to an end")
        kind = node[0]
        if kind == "do it":
            self.get(node[1])
        elif kind == "block":
            for part in node[1]:
                self.do(part)
        elif kind == "if":
            self.do(node[2] if self.get(node[1]) else node[3])
        elif kind == "declare":
            values, types = self.locals[-1]
            types[node[2]] = node[1]
            values[node[2]] = convert(self.get(node[3]) if node[3] else 0, node[1])
        elif kind in ("for", "do"):
            first = kind == "do"
            if not first:
                self.do(node[1])
            test, body = (node[1], node[2]) if first else (node[2], node[4])
            while first or test is None or self.get(test):
                first = False
                try:
                    self.do(body)
                except _Break:
                    break
                except _Continue:
                    pass
                if kind == "for" and node[3]:
                    self.get(node[3])
                self.do(("none",))
        elif kind == "switch":
            value, on = self.get(node[1]), False
            marks = [part for part in node[2] if part[0] == "case"]
            start = next((m for m in marks if m[1] and self.get(m[1]) == value), next((m for m in marks if not m[1]), None))
            try:
                for part in node[2]:
                    on |= part is start
                    if on and part[0] != "case":
                        self.do(part)
            except _Break:
                pass
        elif kind == "return":
            raise _Return(self.get(node[1]) if node[1] else 0)
        elif kind == "break":
            raise _Break
        elif kind == "continue":
            raise _Continue

    def put(self, target: Any, value: Any) -> Any:
        if target[0] == "me":
            if target[1] not in self.me:
                raise CError(f"me->{target[1]}: there is no such attribute")
            self.me[target[1]] = value = convert(value, self.types.get(target[1], "int"))
        elif target[0] == "name" and self.locals and target[1] in self.locals[-1][0]:
            values, types = self.locals[-1]
            values[target[1]] = value = convert(value, types.get(target[1], "int"))
        else:
            raise CError(f"{target[1]} cannot be assigned here")
        return value

    def get(self, node: Any) -> Any:
        kind = node[0]
        if kind == "value":
            return node[1]
        if kind == "me":
            if node[1] not in self.me:
                raise CError(f"me->{node[1]}: there is no such attribute")
            return self.me[node[1]]
        if kind == "name":
            name = node[1]
            if self.locals and name in self.locals[-1][0]:
                return self.locals[-1][0][name]
            if name in self.names:
                return self.names[name]
            if name in ("true", "false", "NULL"):
                return name == "true"
            if name in ("me", "e", "this"):
                return Reference(name)
            raise CError(f"{name} is not known")
        if kind == "member":
            return self.call("." + node[2], [self.get(node[1])])
        if kind == "call":
            return self.call(node[1], [self.get(a) for a in node[2]])
        if kind == "cast":
            value = self.get(node[2])
            return convert(value, node[1]) if "void" not in node[1] else value
        if kind == "assign":
            return self.put(node[1], self.get(node[2]))
        if kind == "after":
            value = self.get(node[1])
            self.put(node[1], value + (1 if node[2] == "+" else -1))
            return value
        if kind == "if else":
            return self.get(node[2] if self.get(node[1]) else node[3])
        if kind == "comma":
            self.get(node[1])
            return self.get(node[2])
        if kind == "unary":
            value = self.get(node[2])
            return {"-": lambda: -value, "+": lambda: +value, "!": lambda: not value, "~": lambda: ~int(value)}[node[1]]()
        op, left = node[1], self.get(node[2])
        if op == "&&":
            return bool(left) and bool(self.get(node[3]))
        if op == "||":
            return bool(left) or bool(self.get(node[3]))
        right = self.get(node[3])
        try:
            return _ARITHMETIC[op](left, right)
        except ZeroDivisionError as error:
            raise CError("division by zero") from error
        except TypeError as error:
            raise CError(f"{left} {op} {right} cannot be computed") from error


def _divide(a: Any, b: Any) -> Any:
    if isinstance(a, float) or isinstance(b, float):
        return a / b
    quotient = abs(a) // abs(b)
    return quotient if (a < 0) == (b < 0) else -quotient


_ARITHMETIC: dict[str, Callable[[Any, Any], Any]] = {
    "+": lambda a, b: a + b, "-": lambda a, b: a - b, "*": lambda a, b: a * b, "/": _divide, "%": lambda a, b: a - _divide(a, b) * b,
    "<<": lambda a, b: int(a) << int(b), ">>": lambda a, b: int(a) >> int(b), "&": lambda a, b: int(a) & int(b),
    "|": lambda a, b: int(a) | int(b), "^": lambda a, b: int(a) ^ int(b), "==": lambda a, b: a == b, "!=": lambda a, b: a != b,
    "<": lambda a, b: a < b, "<=": lambda a, b: a <= b, ">": lambda a, b: a > b, ">=": lambda a, b: a >= b}
