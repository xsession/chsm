"""A new CRF module (library, drawing, unit test) from module_template/."""
from __future__ import annotations

import json
from pathlib import Path

import jinja2

from .project import identifier

TEMPLATE = Path(__file__).resolve().parent / "module_template"


def fields() -> dict[str, str]:
    """What can be given, with the defaults."""
    return json.loads((TEMPLATE / "cookiecutter.json").read_text(encoding="utf-8"))


def create(folder: str | Path, name: str, **values: str) -> Path:
    if not name.strip():
        raise ValueError("the module needs a name")
    values = {**fields(), **{k: v for k, v in values.items() if k in fields()}, "module_name": identifier(name)}
    folder = Path(folder)
    if not folder.is_dir():
        raise FileNotFoundError(f"{folder} does not exist")
    out = folder / values["module_name"]
    if out.exists():
        raise FileExistsError(f"{out} is already there")
    env = jinja2.Environment(keep_trailing_newline=True)

    def fill(text: str) -> str:
        return env.from_string(text).render(cookiecutter=values)

    root = TEMPLATE / "{{cookiecutter.module_name}}"
    for source in sorted(root.rglob("*")):
        if source.is_dir():
            continue
        target = out / fill(source.relative_to(root).as_posix())
        target.parent.mkdir(parents=True, exist_ok=True)
        text = source.read_text(encoding="utf-8")
        target.write_text(fill(text), encoding="utf-8")
    return out
