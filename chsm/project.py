"""Code from a drawing.

Two ways:

- ``generate(model, name, target)``: the built-in targets, without any setup. Returns the files as text.
- ``Project(path).run()``: the jobs of ``.chsm/settings.json`` (or ``.chsm/<name>.json``) in the folder of the file or
  one above it. A job names a template (one of ``templates/`` or of the ``.chsm`` folder), its parameters and its output.
"""
from __future__ import annotations

import json
import re
from dataclasses import dataclass, field
from pathlib import Path

import jinja2

from . import __version__, drawing
from .hsm import StateMachine
from .languages import LANGUAGES, _ports, flat

HERE = Path(__file__).resolve().parent


class ProjectError(ValueError):
    pass


@dataclass
class Target:
    title: str
    files: dict[str, str]                                 # name of the file ({name}: of the machine) -> template
    parameters: dict = field(default_factory=dict)
    keep: tuple = ()                                      # files that belong to the user once they exist
    language: str = ""                                    # of languages.py; its templates also get ``data.machine``


TARGETS = {
    "c": Target("C, simple machine (no library)", {"{name}.h": "plain_h.jinja", "{name}.c": "plain_c.jinja", "{name}_functions.c": "plain_functions.jinja",
                                            "{name}_config.h": "config_h.jinja"}, keep=("{name}_functions.c", "{name}_config.h"), language="cpp"),
    "crf": Target("C, CRF-based machine (queues, pools)", {"{name}.h": "crf_h.jinja", "{name}_functions.h": "chsm_h_template.jinja", "{name}.c": "chsm_c_template.jinja",
                                                           "{name}_functions.c": "crf_functions.jinja", "{name}_config.h": "config_h.jinja"}, {
        "init_signal": "C_SIG_INIT", "signal_prefix": "", "switch_variable": "e_pst->sig", "func_params": "chsm_tst *self, const cevent_tst *e_pst",
        "func_args": "self, e_pst", "func_return_type": "chsm_result_ten", "guard_return_type": "bool", "transition_func": "chsm_transition",
        "ignore_func": "chsm_ignored", "top_func": "{name}_top", "state_id_type": "{name}_state_id_ten", "include_guard": "{NAME}_FUNCTIONS_H"},
                  keep=("{name}.h", "{name}_functions.c", "{name}_config.h"), language="cpp"),
    "cpp": Target("C++", {"{name}.hpp": "cpp_h.jinja", "{name}.cpp": "cpp.jinja", "{name}_config.h": "config_h.jinja"},
                  keep=("{name}_config.h",), language="cpp"),
    "csharp": Target("C#", {"{Name}.cs": "csharp.jinja"}, {"namespace": ""}, language="csharp"),
    "rust": Target("Rust", {"{name}.rs": "rust.jinja"}, language="rust"),
    "java": Target("Java", {"{Name}.java": "java.jinja"}, {"package": ""}, language="java"),
    "python": Target("Python", {"{name}.py": "python.jinja"}, language="python"),
    "typescript": Target("TypeScript", {"{name}.ts": "typescript.jinja"}, language="typescript"),
    "javascript": Target("JavaScript", {"{name}.mjs": "javascript.jinja"}, language="javascript"),
    "verilog": Target("Verilog", {"{name}.v": "verilog.jinja"}, language="verilog"),
    "vhdl": Target("VHDL 2008", {"{name}.vhd": "vhdl.jinja"}, language="vhdl"),
    "drawio": Target("draw.io", {"{name}.drawio": "drawio.jinja"}, {"title": "{name}", "scale": 10}),
}

# The two kinds of machine in C. The drawing says which one it is ("kind"); the other languages do not care.
KINDS = {
    "simple": {"target": "c", "title": "Simple", "help": "Plain C that needs no library: you call lamp_dispatch(&lamp, LAMP_SWITCH) and it is done when that returns."},
    "crf": {"target": "crf", "title": "CRF-based", "help": "An active object of the CRF library: events with data wait in its queue, can be deferred and recalled, and may come from interrupts."},
}


def kind(model: dict, jobs=()) -> str:
    """What the drawing says; of older ones: what their jobs make of them, and whether they call functions of CRF."""
    if model.get("kind") in KINDS:
        return model["kind"]
    crf = any(j.get("target") == "crf" or j.get("template") == TARGETS["crf"].files["{name}.c"] for j in jobs)
    text = [line for s in model["states"].values() for line in s.get("text", ())] + [t["label"] for t in model["transitions"].values()]
    return "crf" if crf or re.search(r"\bchsm_(defer|recall)\s*\(", "\n".join(text)) else "simple"


def _environment(*folders: Path, language: str = "") -> jinja2.Environment:
    env = jinja2.Environment(loader=jinja2.FileSystemLoader([str(f) for f in (HERE / "templates", *folders)]),
                             trim_blocks=True, lstrip_blocks=True, keep_trailing_newline=True)
    env.filters.update(call=_call, reached=_reached, word=LANGUAGES[language].word if language else str, bits=lambda n: max(1, int(n).bit_length()),
                       binary=lambda n, width: f"{n:0{width}b}", vhdl_names=lambda names: _ports(names, LANGUAGES["vhdl"]), rust_cast=_rust_cast)
    return env


def _call(function, first: str = "") -> str:
    """(name, parameters) as a C call; ``first`` comes before the parameters."""
    name, parameters = function
    return f"{name}({', '.join(a for a in (first, parameters) if a)})"


def _reached(guards: dict):
    """The branches of a signal up to the first transition without a guard: what comes after it never runs."""
    for name, guard in guards.items():
        yield name, guard
        if not name and guard["target"]:
            return


def _rust_cast(value: str, type_: str) -> str:
    """A parameter in the type that the function wants; texts and plain numbers have it already."""
    if value[0] == '"' or value in ("true", "false") or re.fullmatch(r"-?(0x[0-9a-fA-F]+|\d+)" if type_[0] == "i" else r"-?\d+\.\d+", value):
        return value
    return f"{value} as {type_}" if re.fullmatch(r"[\w.]+", value) else f"({value}) as {type_}"


def machine(model: dict) -> dict:
    """The intermediate form that the templates get (docs/tutorial/ch3_ir_reference)."""
    data = dict(StateMachine(model).data)
    for key, value in data.items():
        if isinstance(value, set):
            data[key] = sorted(value)
    for i, state in enumerate(data["states"].values()):   # a number for every state, as the enumerations use it
        state.setdefault("num", 10000 + i)
    data["variables"] = model.get("variables") or ""
    data["choosers"] = sorted({s["title"] for s in data["states"].values() if s["type"] == "call"})
    data["guards"] = sorted({*data["user_guards"], *data["user_inc_guards"]})
    data["functions"] = sorted({*data["user_funcs"], *data["user_inc_funcs"]} - {*data["guards"], *data["choosers"]})
    data["arguments"], data["code"] = arguments(data, model.get("code") or {})
    data["version"] = __version__
    return data


def split(parameters: str) -> list[str]:
    """The parameters of a call, divided at the commas that are not inside of parentheses or quotes."""
    out, depth, quoted = [""], 0, ""
    for c in parameters:
        if quoted:
            quoted = "" if c == quoted else quoted
        elif c in "\"'":
            quoted = c
        elif c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif c == "," and not depth:
            out.append("")
            continue
        out[-1] += c
    return [a.strip() for a in out] if parameters.strip() else []


def calls(data: dict):
    """Every call of the machine: (function, parameters)."""
    for state in data["states"].values():
        if state["type"] == "call":
            yield state["title"], state.get("params", "")
        for guard in [*state["guards"].values(), *(g for s in state["signals"].values() for g in s["guards"].values())]:
            yield from guard["funcs"]
            if guard["guard_func"]:
                yield guard["guard_func"], guard["guard_param"]
        for signal in state["sys_signals"].values():
            yield from signal.get("funcs", ())


def arguments(data: dict, code: dict[str, str]) -> tuple[dict[str, list[str]], dict[str, str]]:
    """The parameters of every function as C declares them, and the bodies without their first line.

    A body can begin with a line that names them: ``(uint16_t limit)``. Else the first call tells how many there are."""
    found: dict[str, list[str]] = {name: [] for name in [*data["functions"], *data["guards"], *data["choosers"]]}
    bodies = {}
    for name, parameters in calls(data):
        if name in found and not found[name]:
            found[name] = [("const char *" if a[0] == '"' else "float " if re.fullmatch(r"[-+]?\d*\.\d*([eE][-+]?\d+)?[fF]?", a) else "int ") + f"p{i}"
                           for i, a in enumerate(split(parameters), 1)]
    for name, text in code.items():
        name = name.removesuffix("()")
        head = re.match(r"\(([^)]*)\)[ \t]*(\n|$)", text)
        if head:
            found[name] = split(head[1])
        bodies[name] = (text[head.end():] if head else text).strip("\n").rstrip()
    return found, bodies


def identifier(name: str) -> str:
    name = re.sub(r"\W+", "_", name).strip("_") or "machine"
    return f"m_{name}" if name[0].isdigit() else name


def generate(model: dict, name: str, target: str = "c", parameters: dict | None = None) -> dict[str, str]:
    if target not in TARGETS:
        raise ProjectError(f"unknown target {target}: one of {', '.join(TARGETS)}")
    name, wanted = identifier(name), TARGETS[target]
    words = {"name": name, "NAME": name.upper(), "Name": "".join(p[:1].upper() + p[1:] for p in name.split("_"))}
    data = machine(model)
    values = {k: v.format(**words) if isinstance(v, str) else v for k, v in wanted.parameters.items()}
    if target == "crf":
        values["include_list"] = ["chsm.h", "cevent.h", "stdbool.h", f"{name}.h"]
    # an action of the machine may have the name that a generated function would get (lamp_init)
    used = {*data["functions"], *data["guards"], *data["choosers"]}
    taken = any(f"{name}_{part}" in used for part in ("init", "dispatch", "trace", "command", "state_name", "signal_name", "handle"))
    if target == "crf":
        _crf(values, data, name, used)
    values.update(words, api=f"{name}_machine" if taken else name, **(parameters or {}))
    if wanted.language:
        data["machine"] = flat(data, wanted.language)
    env, out = _environment(language=wanted.language), {}
    for file, template in wanted.files.items():
        if target == "crf" and file.endswith(".c"):
            values = {**values, "include_list": ["chsm.h", "cevent.h", f"{name}.h", f"{name}_functions.h"]}
        text = env.get_template(template).render(data={**data, "template_params": values, "raw_data": model}).strip()
        if target == "crf" and file == "{name}.c":        # there "self" is the chsm_tst that the machine begins with
            text = re.sub(r"\b(?:self|me)\s*->\s*(%s)\b" % "|".join(values["variables"] or ["(?!)"]), rf"(({name}_tst *)self)->\1", text)
        if text:                                          # nothing to say: no file (a machine without constants)
            out[file.format(**words)] = text + "\n"
    return out


def _crf(values: dict, data: dict, name: str, used: set) -> None:
    """What the templates of CRF need to be complete: the signals, the object and the functions, not only the states."""
    states = {s["title"] for s in data["states"].values() if s["type"] == "normal"}
    others = {*data["user_signals"], *states, *used}
    values["variables"] = [found[1] for line in data["variables"].splitlines() if (found := re.search(r"(\w+)\s*(?:\[[^\]]*\]\s*)*(?:=.*)?;", line.split("//")[0]))]
    values["ctor"] = f"{name}_machine_ctor" if f"{name}_ctor" in used else f"{name}_ctor"
    if any(s.upper() in others for s in states):          # the enumeration of the states needs names of its own
        values["state_id_prefix"] = f"{name.upper()}_ID_"
    values["library"] = [f for f in data["functions"] if f.startswith("chsm_")]
    values["called_with"] = {*data["user_inc_funcs"], *data["user_inc_guards"]}


def _mine(target: str, name: str) -> set[str]:
    return {k.format(name=identifier(name), NAME="", Name="") for k in TARGETS[target].keep}


def missing(model: dict, files: dict[str, str], folder: str | Path, target: str, name: str, headers: str | Path | None = None) -> dict[str, list[str]]:
    """What the drawing has and the files that belong to the user do not have yet: {file: [name]}."""
    data, out = machine(model), {}
    names = [*data["user_signals"], *data["functions"], *data["guards"], *data["choosers"], *flat(data, "cpp")["constants"]]
    for file in _mine(target, name) & set(files):
        path = _place(file, folder, headers)
        if path.exists():
            there = path.read_text(encoding="utf-8", errors="replace")
            absent = [n for n in names if re.search(rf"\b{n}\b", files[file]) and not re.search(rf"\b{n}\b", there)]
            if absent:
                out[file] = sorted(absent)
    return dict(sorted(out.items()))


def _place(file: str, folder: str | Path, headers: str | Path | None) -> Path:
    return Path(headers if headers and file.endswith((".h", ".hpp")) else folder) / file


def save(files: dict[str, str], folder: str | Path, target: str = "c", name: str = "", headers: str | Path | None = None) -> list[Path]:
    """Writes generated files; those that are the user's (the functions) are only written when they are not there."""
    written = []
    Path(folder).mkdir(parents=True, exist_ok=True)
    mine = _mine(target, name)
    for file, text in files.items():
        path = _place(file, folder, headers)
        if file in mine and path.exists():
            continue
        if not path.exists() or path.read_text(encoding="utf-8") != text:
            path.write_text(text, encoding="utf-8")
        written.append(path)
    return written


class Project:
    """A header (or any key of the settings) or a drawing, with the jobs that belong to it."""

    def __init__(self, path: str | Path):
        self.path = Path(path).resolve()
        self.settings_path = self._find_settings()
        settings = json.loads(self.settings_path.read_text(encoding="utf-8")) if self.settings_path else {}
        entry = settings.get(self.path.name)
        if not entry and self.path.suffix == ".html":     # opened by its drawing
            entry = next(({**e, "key": k} for k, e in settings.items() if isinstance(e, dict) and e.get("jobs") and e.get("drawing")
                          and self._beside(k, e["drawing"]) == self.path), None)
        self.entry = entry or {}
        self.jobs = self.entry.get("jobs", [])
        self.base = self.path.parent                      # what the paths of the jobs start from
        if "key" in self.entry:
            self.base = self._base_of(self.entry["key"], self.entry["drawing"])
        self.drawing = (self.base / self.entry["drawing"]).resolve() if self.entry.get("drawing") else (
            self.path if self.path.suffix == ".html" else self.path.parent / f"{self.path.stem}.html")

    def _find_settings(self) -> Path | None:
        for folder in (self.path.parent, *self.path.parent.parents):
            for name in (f"{self.path.stem}.json", "settings.json"):
                if (folder / ".chsm" / name).is_file():
                    return folder / ".chsm" / name
        return None

    def _base_of(self, key: str, drawing_path: str) -> Path:
        """The folder of a key: where the file of that name lies, as the paths are relative to it."""
        root = self.settings_path.parent.parent           # type: ignore[union-attr]
        for found in sorted(root.rglob(key)):
            if (found.parent / drawing_path).resolve() == self.path:
                return found.parent
        return self.path.parent

    def _beside(self, key: str, drawing_path: str) -> Path:
        return (self._base_of(key, drawing_path) / drawing_path).resolve()

    @property
    def name(self) -> str:
        return Path(self.entry.get("key", self.path.name)).stem

    def model(self) -> dict:
        return drawing.read(self.drawing) if self.drawing.is_file() else drawing.empty()

    def run(self, model: dict | None = None) -> list[Path]:
        """Runs every job and returns the files it wrote."""
        if not self.jobs:
            raise ProjectError(f"no jobs for {self.path.name}: write them into .chsm/settings.json, or use one of the built-in targets")
        model = model or self.model()
        data, out = machine(model), []
        for job in self.jobs:
            if job.get("target"):
                out += self._target(job, model)
            else:
                out.append(self._job(job, dict(data), model))
        return out

    def _target(self, job: dict, model: dict) -> list[Path]:
        """A job with one of the built-in targets: ``output`` is a folder, ``headers`` one for the headers."""
        folders = [(self.base / job.get(key, job.get("output", "."))).resolve() for key in ("output", "headers")]
        for folder in folders:
            if not folder.is_dir():
                raise ProjectError(f"{job.get('title', job['target'])}: the folder {folder} does not exist")
        return save(generate(model, self.name, job["target"], job.get("template_params")), folders[0], job["target"], self.name, folders[1])

    def _job(self, job: dict, data: dict, model: dict) -> Path:
        for key in ("output", "template"):
            if not job.get(key):
                raise ProjectError(f"{job.get('title', 'a job')}: {key!r} is missing")
        path = (self.base / job["output"]).resolve()
        if not path.parent.is_dir():
            raise ProjectError(f"{job.get('title', path.name)}: the folder {path.parent} does not exist")
        data["template_params"] = job.get("template_params", {})
        if job.get("raw_data"):
            data["raw_data"] = model
        if job.get("dump_ir"):
            self.drawing.with_suffix(".json").write_text(_compact(data) + "\n", encoding="utf-8")
        folder = self.settings_path.parent                # type: ignore[union-attr]
        if job.get("language"):                           # a template for a language of languages.py
            data["machine"] = flat(data, job["language"])
        try:
            text = _environment(folder, language=job.get("language", "")).get_template(job["template"]).render(data=data)
        except jinja2.TemplateError as error:
            raise ProjectError(f"{job.get('title', path.name)}: {type(error).__name__} in {job['template']}: {error}") from error
        marks = job.get("insert") or {}
        if marks:
            text = insert(path, marks.get("start_mark", ""), marks.get("end_mark", ""), text)
        elif job.get("once") and path.exists():
            return path
        path.write_text(text, encoding="utf-8")
        return path


def _compact(value, indent: str = "") -> str:
    """JSON with everything small on one line."""
    flat = json.dumps(value)
    inner = indent + "    "
    if not isinstance(value, (dict, list, tuple)) or len(flat) + len(indent) <= 120:
        return flat
    if isinstance(value, dict):
        return "{\n" + ",\n".join(f"{inner}{json.dumps(str(k))}: {_compact(v, inner)}" for k, v in value.items()) + f"\n{indent}}}"
    return "[\n" + ",\n".join(inner + _compact(v, inner) for v in value) + f"\n{indent}]"


def insert(path: Path, start: str, end: str, text: str) -> str:
    """The text of a file with what stands between two marked lines replaced."""
    if not start or not end:
        raise ProjectError(f"{path.name}: an insertion needs start_mark and end_mark")
    if not path.is_file():
        raise ProjectError(f"{path} does not exist; an insertion needs a file with the two marks")
    lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
    first = next((i for i, line in enumerate(lines) if start in line), None)
    last = next((i for i, line in enumerate(lines) if first is not None and i > first and end in line), None)
    if first is None or last is None:
        raise ProjectError(f"{path.name}: the marks {start!r} and {end!r} were not found")
    return "".join([*lines[:first + 1], text.rstrip("\n") + "\n", *lines[last:]])
