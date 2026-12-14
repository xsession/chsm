"""What the templates of the programming languages need: the machine as plain lists, with names, types and parameters
written the way the language wants them. A new language is one entry in LANGUAGES and one template.

``flat(data, language)`` gives, to every template alike:

    states     [{name, number, signals: [{name, branches}], after: [branch]}]   ``after``: tried after every event
    branch     {guard, calls, target, chooser}     guard, calls, chooser: {name, args, key, text}; target: name of a state
    start      {calls, target}
    functions, guards, choosers   [{name, parameters: [{name, type}], note, code}]
    signals    [{name, note}],  variables [{name, type, value, note}],  constants [name]
"""
from __future__ import annotations

import re
from dataclasses import dataclass, field

# the integers of C, all of them as "int" or, where an int of 32 bits is too small, "long"
_LONG = re.compile(r"\b(u?int64_t|uint32_t|size_t|long|unsigned\s*(int)?$)")


@dataclass(frozen=True)
class Language:
    name: str
    types: dict = field(default_factory=dict)             # int, long, float, bool, string
    receiver: str = "this."                               # before a variable of the machine
    reserved: str = ""                                    # words that cannot be names (or are taken by the template)
    words: dict = field(default_factory=dict)             # true, false, NULL where they differ
    float_suffix: str = ""
    constant: str = ""                                    # before a constant of the machine
    state: str = ""                                       # before the name of a state

    def word(self, name: str) -> str:
        return f"{name}_" if name in self.reserved.split() else name

    def type(self, ctype: str) -> str:
        ctype = ctype.replace("const", "").strip()
        kind = "string" if re.fullmatch(r"char\s*\*", ctype) else "bool" if ctype in ("bool", "_Bool") else \
            "float" if re.search(r"\b(float|double)\b", ctype) else "long" if _LONG.search(ctype) else "int"
        return self.types.get(kind, "")

    def value(self, text: str, states=()) -> str:
        """A parameter or a first value, from C. Names that are nothing else are the constants."""
        def part(found: re.Match) -> str:
            if found["text"]:
                return found["text"]
            if found["member"]:
                return self.receiver + self.word(found["member"])
            if found["float"]:
                digits = found["float"]
                return (digits + "0" if digits.endswith(".") else "0" + digits if digits[0] == "." else digits) + self.float_suffix
            if found["number"]:
                return found["number"]
            word = found["word"]
            if word in states:
                return self.state + self.word(word)
            if word in ("true", "false", "NULL") or found["call"] is not None:
                return self.words.get(word, word)
            return self.constant + word
        return re.sub(r"""(?P<text>"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|\b(?:self|me)\s*->\s*(?P<member>\w+)"""
                      r"""|(?P<float>(?<![\w.])(?:\d+\.\d*|\.\d+)(?:[eE][-+]?\d+)?)[fF]?(?![\w.])"""
                      r"""|\b(?P<number>0[xX][0-9a-fA-F]+|\d+)[uUlL]*\b|\b(?P<word>[A-Za-z_]\w*)\b(?P<call>(?=\s*\())?""", part, text)


_JS = ("arguments await break case catch class const continue debugger default delete do else enum export extends false finally for "
       "function if import in instanceof new null return super switch this throw true try typeof var void while with yield let static "
       "constructor start dispatch state State Signal")
LANGUAGES = {
    "cpp": Language("cpp", {"int": "int", "long": "long", "float": "float", "bool": "bool", "string": "const char *"}, "this->",
                    "alignas and asm auto bool break case catch char class const constexpr continue decltype default delete do double else enum "
                    "explicit export extern false float for friend goto if inline int long mutable namespace new noexcept not nullptr operator or "
                    "private protected public register return short signed sizeof static struct switch template this throw true try typedef typeid "
                    "typename union unsigned using virtual void volatile while xor start dispatch state name State Signal", {"NULL": "nullptr"}, "F", constant="", state="State::"),
    "csharp": Language("csharp", {"int": "int", "long": "long", "float": "float", "bool": "bool", "string": "string"}, "this.",
                       "abstract as base bool break byte case catch char checked class const continue decimal default delegate do double else enum event "
                       "explicit extern false finally fixed float for foreach goto if implicit in int interface internal is lock long namespace new null "
                       "object operator out override params private protected public readonly ref return sbyte sealed short sizeof stackalloc static "
                       "string struct switch this throw true try typeof uint ulong unchecked unsafe ushort using virtual void volatile while "
                       "Start Dispatch CurrentState State Signal", {"NULL": "null"}, "F", constant="", state="State."),
    "java": Language("java", {"int": "int", "long": "long", "float": "float", "bool": "boolean", "string": "String"}, "this.",
                     "abstract assert boolean break byte case catch char class const continue default do double else enum extends final finally float for "
                     "goto if implements import instanceof int interface long native new null package private protected public return short static "
                     "strictfp super switch synchronized this throw throws transient try void volatile while true false start dispatch state getState "
                     "State Signal wait notify", {"NULL": "null"}, "F", constant="", state="State."),
    "javascript": Language("javascript", {}, "this.", _JS, {"NULL": "null"}, constant="this.", state="State."),
    "typescript": Language("typescript", {"int": "number", "long": "number", "float": "number", "bool": "boolean", "string": "string"}, "this.",
                           _JS + " any boolean number string symbol type interface implements package private protected public", {"NULL": "null"}, constant="this.", state="State."),
    "python": Language("python", {"int": "int", "long": "int", "float": "float", "bool": "bool", "string": "str"}, "self.",
                       "False None True and as assert async await break class continue def del elif else except finally for from global if import in is "
                       "lambda nonlocal not or pass raise return try while with yield self start dispatch state State Signal",
                       {"NULL": "None", "true": "True", "false": "False"}, constant="self.", state="State."),
    "rust": Language("rust", {"int": "i32", "long": "i64", "float": "f32", "bool": "bool", "string": "&str"}, "self.variables.",
                     "as async await break const continue crate dyn else enum extern false fn for if impl in let loop match mod move mut pub ref return "
                     "self static struct super trait true type unsafe use where while abstract become box do final macro override priv try typeof "
                     "unsized virtual yield gen Self State Signal v", constant="", state="State::"),
    "verilog": Language("verilog", {}, "", "always and assign begin buf case casex casez default disable edge else end endcase endfunction endmodule "
                        "event for force forever function if initial inout input integer join logic module nand negedge nor not or output parameter "
                        "posedge reg release repeat signed strong0 strong1 supply0 supply1 table task time tri wait wand while wire wor xnor xor "
                        "bit byte do enum final import int interface package return type var void clk rst valid signal state ready following taken running"),
    "vhdl": Language("vhdl", {}, "", "abs access after alias all and architecture array assert attribute begin block body buffer bus case component "
                     "configuration constant disconnect downto else elsif end entity exit file for function generate generic group guarded if impure in "
                     "inertial inout is label library linkage literal loop map mod nand new next nor not null of on open or others out package port "
                     "postponed procedure process pure range record register reject rem report return rol ror select severity shared signal sla sll sra "
                     "srl subtype then to transport type unaffected units until use variable wait when while with xnor xor "
                     "clk rst valid event state ready following taken running rtl std_logic unsigned"),
}
HARDWARE = ("verilog", "vhdl")


def _ports(names: list[str], language: Language) -> dict[str, str]:
    """Names for ports, from calls: s11_id(8) becomes s11_id_8. Different ones also without regard to the case."""
    out, used = {}, set()
    for text in names:
        name = re.sub(r"_+", "_", re.sub(r"\W+", "_", text)).strip("_") or "port"
        name = f"p_{name}" if name[0].isdigit() else name
        if name.lower() in language.reserved.lower().split():
            name += "_i"
        free, number = name, 2
        while free.lower() in used:
            free, number = f"{name}_{number}", number + 1
        used.add(free.lower())
        out[text] = free
    return out


def flat(data: dict, language: str) -> dict:
    """``data``: what project.machine() makes of a drawing."""
    from .project import split                             # project uses this module too

    lang = LANGUAGES[language]
    titles = {s["title"] for s in data["states"].values()}
    variables, constants = _variables(data["variables"], lang), set()
    asked, done, chosen = {}, {}, {}

    def call(name: str, parameters: str, into: dict) -> dict:
        args = split(parameters or "")
        for arg in args:
            plain = re.sub(r"""(["'])(?:\\.|(?!\1).)*\1|\b(?:self|me)\s*->\s*\w+|\b0[xX]\w+|(?<!\w)\d[\w.]*""", " ", arg)
            constants.update(w for w in re.findall(r"[A-Za-z_]\w*(?!\w|\s*\()", plain) if w not in ("true", "false", "NULL", "self", "me") and w not in titles)
        types = [a.rsplit(" ", 1)[0] if " " in a else "int" for a in data["arguments"].get(name, [])]
        text = f"{name}({', '.join(args)})"
        into[text] = None
        return {"name": lang.word(name), "args": [lang.value(a, titles) for a in args], "types": [lang.type(t) for t in types], "key": text, "text": text}

    def branches(guards) -> list[dict]:
        out = []
        for guard in guards:
            target, choice = guard["target_title"] if guard["target"] else "", None
            if target and guard.get("target_type") == "call":
                choice, target = call(target, guard.get("target_params", ""), chosen), ""
            out.append({"guard": call(guard["guard_func"], guard["guard_param"], asked) if guard["guard_func"] else None,
                        "calls": [call(f, p, done) for f, p in guard["funcs"] if f], "target": target, "chooser": choice})
            if not guard["guard_func"] and (target or choice):
                break                                     # nothing after it is reached
        return out

    states = [{"name": s["title"], "word": lang.word(s["title"]), "number": i,
               "signals": [{"name": n, "word": lang.word(n), "branches": branches(g["guards"].values())} for n, g in sorted(s["signals"].items())],
               "after": branches(g for g in s["guards"].values() if g["guard_func"])}
              for i, s in enumerate(sorted((s for k, s in data["states"].items() if s["type"] == "normal" and k != "__top__"), key=lambda s: s["num"]))]
    for state in states:                                  # whether what follows the signals can be reached at all
        for signal in state["signals"]:
            signal["ends"] = any(not b["guard"] and (b["target"] or b["chooser"]) for b in signal["branches"])
    first = data["states"]["__top__"]["sys_signals"]["init"]
    start = {"calls": [call(f, p, done) for f, p in first["funcs"] if f], "target": first["target_title"]}
    notes = data.get("notes") or {}

    def functions(names: list[str]) -> list[dict]:
        out = []
        for name in names:
            declared = [(a.rsplit(" ", 1) if " " in a and not a.rsplit(" ", 1)[1].startswith("*") else [a.rsplit("*", 1)[0] + "*", a.rsplit("*", 1)[-1]])
                        if " " in a or "*" in a else ["int", a] for a in data["arguments"].get(name, []) if a != "void"]
            out.append({"name": lang.word(name), "parameters": [{"name": lang.word(n), "type": lang.type(t)} for t, n in declared],
                        "note": " ".join((notes.get(f"{name}()") or notes.get(name) or "").split()), "code": data["code"].get(name, "")})
        return out

    machine = {"states": states, "start": start, "functions": functions(data["functions"]), "guards": functions(data["guards"]),
               "choosers": functions(data["choosers"]), "variables": variables,
               "signals": [{"name": s, "word": lang.word(s), "note": " ".join((notes.get(s) or "").split())} for s in data["user_signals"]],
               "constants": sorted(constants - {v["name"] for v in variables})}
    if language in HARDWARE:
        ports = _ports([*asked, *done, *chosen], lang)
        machine["ports"] = {"guards": [{"name": ports[k], "text": k} for k in asked], "calls": [{"name": ports[k], "text": k} for k in done],
                            "choosers": [{"name": ports[k], "text": k} for k in chosen]}
        for b in [start, *(b for s in states for b in [*s["after"], *(x for g in s["signals"] for x in g["branches"])])]:
            for c in [*b["calls"], b.get("guard"), b.get("chooser")]:
                if c:
                    c["port"] = ports[c["key"]]
    return machine


def _variables(text: str, lang: Language) -> list[dict]:
    out = []
    for line in text.splitlines():
        code, _, note = line.partition("//")
        found = re.fullmatch(r"\s*([A-Za-z_][\w\s]*?[\s*]+)([A-Za-z_]\w*)\s*(?:=\s*(.+?))?\s*;?\s*", code)
        if found:
            ctype = found[1].strip()
            kind = "bool" if ctype == "bool" else "float" if re.search(r"\b(float|double)\b", ctype) else "int"
            out.append({"name": lang.word(found[2]), "type": lang.type(ctype), "kind": kind, "note": note.strip(),
                        "value": lang.value(found[3] or {"bool": "false", "float": "0.0"}.get(kind, "0"))})
    return out
