"""Drawing files: an HTML page that shows the machine in any browser, with the model as JSON inside."""
from __future__ import annotations

import html
import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
TEMPLATES = HERE / "templates"
WEB = HERE / "web"
DATA = re.compile(r"""<pre\s+id=['"]chsm-json-data['"]\s*>\s*(?P<json>.+?)\s*</pre\s*>""", re.DOTALL)
ROW = 2                                                   # height of a text line, in drawing units


class DrawingError(ValueError):
    """Not a drawing of CHSM."""


def empty() -> dict:
    return complete(json.loads((TEMPLATES / "model.json").read_text(encoding="utf-8")))


def complete(model: dict) -> dict:
    """Adds what older files do not have. ``code`` and ``variables`` are optional: bodies of functions in C, and
    the variables they use; the simulation runs them and the generator writes them. ``kind``: simple, crf or not said.
    ``tests``: saved sequences of events (sequences.py)."""
    if not isinstance(model, dict) or "__top__" not in model.get("states", {}):
        raise DrawingError("this is not a drawing of CHSM: it has no states")
    for key, value in (("connectors", {}), ("transitions", {}), ("notes", {}), ("view", {"translate": [10, 10], "scale": 10}),
                       ("code", {}), ("variables", ""), ("kind", ""), ("tests", [])):
        model.setdefault(key, value)
    return model


def parse(text: str) -> dict:
    found = DATA.search(text)
    if not found:
        raise DrawingError("there is no state machine in this file")
    raw = found["json"]
    try:
        return complete(json.loads(raw))
    except json.JSONDecodeError:
        pass
    try:                                                  # the data may have gone through an HTML tool
        return complete(json.loads(html.unescape(raw)))
    except json.JSONDecodeError as error:
        raise DrawingError(f"the data of the state machine cannot be read: {error}") from error


def read(path: str | Path) -> dict:
    return parse(Path(path).read_text(encoding="utf-8", errors="replace"))


def page(model: dict, svg: str = "") -> str:
    """The text of a drawing file. ``svg`` is the drawing as the editor shows it; without it, it is drawn here."""
    template = (TEMPLATES / "template.html").read_text(encoding="utf-8")
    theme, style, script = ((path).read_text(encoding="utf-8") for path in (
        WEB / "themes" / "default.css", WEB / "drawing.css", TEMPLATES / "wheel.js"))
    data = json.dumps(model, indent=4).replace("</", "<\\/")
    return template.format(style=style, theme_style=theme, drawing=svg or draw(model), json_data=data, script=script)


def write(path: str | Path, model: dict, svg: str = "") -> None:
    Path(path).write_text(page(model, svg), encoding="utf-8")


def _arrow(vertices: list) -> str:
    (ax, ay), (bx, by) = vertices[-2:]
    for a, b in zip(vertices[-2::-1], vertices[:0:-1]):   # the last piece that has a length
        if a != b:
            (ax, ay), (bx, by) = a, b
            break
    turn = (" rotate(-90)" if ay < by else " rotate(90)") if ax == bx else (" rotate(180)" if ax < bx else "")
    ex, ey = vertices[-1]
    return f"translate({ex} {ey}){turn}"


def draw(model: dict) -> str:
    """The SVG of a model, with the classes of drawing.css."""
    text = html.escape
    (tx, ty), scale = model["view"]["translate"], model["view"]["scale"]
    out = ['<svg height="100%" width="100%"><g display="none"><path id="arrow" d="M 0 0 L 0.9 -0.4 L 0.9 0.4 Z" class="arrow_template"/></g>'
           f'<g id="drawing" transform="translate({tx}, {ty}) scale({scale}, {scale})">']
    for tr in model["transitions"].values():
        if len(tr["vertices"]) < 2:
            continue
        path = " L ".join(f"{x} {y}" for x, y in tr["vertices"])
        out.append(f'<g><path d="M {path}" class="transition_line"/><use href="#arrow" transform="{_arrow(tr["vertices"])}" class="transition_arrow"/>'
                   f'<text x="{tr["label_pos"][0]}" y="{tr["label_pos"][1]}" class="transition_label">{text(tr["label"])}</text></g>')
    for state in model["states"].values():
        if state["type"] == "top":
            continue
        (x, y), (w, h) = state["pos"], state["size"]
        if state["type"] == "initial":
            out.append(f'<circle cx="{x}" cy="{y}" class="initial_state"/>')
            continue
        line = ROW * (1 + len(state["text"]))
        rows = "".join(f'<tspan x="{ROW * 0.3:g}" dy="{ROW}">{text(row)}</tspan>' for row in state["text"])
        out.append(f'<g transform="translate({x}, {y})"><rect x="0" y="0" width="{w}" height="{h}" class="state_body"/>'
                   f'<line x1="0" y1="{ROW}" x2="{w}" y2="{ROW}" class="state_separator"/><line x1="0" y1="{line}" x2="{w}" y2="{line}" class="state_separator"/>'
                   f'<text x="{ROW * 0.3:g}" y="{ROW * 0.8:g}" class="state_title">{text(state["title"])}</text>'
                   f'<text x="{ROW * 0.3:g}" y="{ROW * 0.8:g}" class="state_text">{rows}</text></g>')
    return "".join(out) + "</g></svg>"
