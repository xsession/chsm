"""A new module: ``simple`` and ``crf`` begin with a small machine (drawing, code, a test that builds with CMake),
``driver`` is a CRF module for a sensor on I2C from module_template/."""
from __future__ import annotations

import json
from pathlib import Path

import jinja2

from . import drawing, edit
from .project import KINDS as MACHINES, Project, identifier

TEMPLATE = Path(__file__).resolve().parent / "module_template"
STARTER = Path(__file__).resolve().parent / "module_starter"
KINDS = (*MACHINES, "driver")


def fields() -> dict[str, str]:
    """What can be given, with the defaults."""
    return json.loads((TEMPLATE / "cookiecutter.json").read_text(encoding="utf-8"))


def example(name: str, kind: str) -> dict:
    """Something that is on for a while: entry and exit, an event that counts, a guard with a parameter."""
    model = drawing.empty()
    off = edit.apply(model, {"do": "add_state", "title": "off"})
    on = edit.apply(model, {"do": "add_state", "title": "on"})
    edit.apply(model, {"do": "set_text", "state": on, "text": f"entry/ {name}_on()\nexit/ {name}_off()\nTICK/ {name}_count()"})
    edit.apply(model, {"do": "set_initial", "state": off})
    for start, end, label in ((off, on, "SWITCH"), (on, off, "SWITCH"), (on, off, f"[{name}_is_over(3)]")):
        edit.apply(model, {"do": "add_transition", "start": start, "end": end, "label": label})
    edit.apply(model, {"do": "arrange"})
    model.update(kind=kind, variables="bool lit = false;\nuint16_t ticks = 0;  // since it is on", code={
        f"{name}_on": "self->lit = true;\nself->ticks = 0;", f"{name}_off": "self->lit = false;", f"{name}_count": "self->ticks++;",
        f"{name}_is_over": "(uint16_t limit)\nreturn self->ticks >= limit;"})
    model["notes"].update({"SWITCH": "the button", "TICK": "one second"})
    return model


def create(folder: str | Path, name: str, kind: str = "driver", **values: str) -> Path:
    if kind not in KINDS:
        raise ValueError(f"unknown kind of module {kind}: one of {', '.join(KINDS)}")
    if not name.strip():
        raise ValueError("the module needs a name")
    values = {**fields(), **{k: v for k, v in values.items() if k in fields()}, "module_name": identifier(name), "kind": kind}
    folder = Path(folder)
    if not folder.is_dir():
        raise FileNotFoundError(f"{folder} does not exist")
    out = folder / values["module_name"]
    if out.exists():
        raise FileExistsError(f"{out} is already there")
    env = jinja2.Environment(keep_trailing_newline=True, trim_blocks=kind != "driver")

    def fill(text: str) -> str:
        return env.from_string(text).render(cookiecutter=values)

    root = TEMPLATE / "{{cookiecutter.module_name}}" if kind == "driver" else STARTER
    for source in sorted(root.rglob("*")):
        if source.is_dir():
            continue
        target = out / fill(source.relative_to(root).as_posix())
        target.parent.mkdir(parents=True, exist_ok=True)
        text = source.read_text(encoding="utf-8")
        target.write_text(fill(text), encoding="utf-8")
    if kind == "driver":
        Project(out / "inc" / f"{out.name}.h").run()
    else:
        for part in ("doc", "inc", "src"):
            (out / part).mkdir(exist_ok=True)
        path = out / "doc" / f"{out.name}.html"
        drawing.write(path, example(out.name, kind))
        Project(path).run()
    return out
