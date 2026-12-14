"""The geometry of the linear view, run by node."""
import json
import shutil
import subprocess
from pathlib import Path

import pytest
from machines import anything, build

MODULE = Path(__file__).resolve().parent.parent / "chsm" / "web" / "modules" / "linear_layout.js"
pytestmark = pytest.mark.skipif(not shutil.which("node"), reason="node is not installed")


def plan(model, tmp_path, folded=()):
    (tmp_path / "layout.mjs").write_text(MODULE.read_text())
    (tmp_path / "model.json").write_text(json.dumps(model))
    (tmp_path / "run.mjs").write_text(f"""import {{ readFileSync }} from 'node:fs'; import {{ layout }} from './layout.mjs';
const p = layout(JSON.parse(readFileSync('model.json')), new Set({json.dumps(list(folded))}), (t) => t.length * 7);
console.log(JSON.stringify({{ rows: p.rows, links: p.links.map((l) => ({{ x: l.x, lane: l.lane, from: l.from, to: l.to, goal: l.goal.index, rows: l.rows.map((r) => r.index) }})) }}));""")
    return json.loads(subprocess.run(["node", "run.mjs"], cwd=tmp_path, check=True, capture_output=True, text=True).stdout)


def test_branches_of_one_signal_are_choices(tmp_path):
    model = build({"a": ("", ["entry/ on()", "GO [hot()]/ cool()", "TICK/ count()"]), "b": ("", []), "*": ("", [])}, [("*", "a", "/ first()"), ("a", "b", "GO"), ("b", "a", "GO")])
    rows = [(r["kind"], r["depth"], f"{r['strong']} {r['text']}".strip()) for r in plan(model, tmp_path)["rows"]]
    assert rows == [("initial", 0, "/ first()"), ("state", 0, "a"), ("action", 1, "entry / on()"), ("trigger", 1, "GO"), ("choice", 2, "[hot()] / cool()"),
                    ("choice", 2, "[else]"), ("trigger", 1, "TICK / count()"), ("state", 0, "b"), ("trigger", 1, "GO")]


@pytest.mark.parametrize("seed", range(5))
def test_links_do_not_run_into_each_other(seed, tmp_path):
    model = anything(seed)
    found = plan(model, tmp_path)
    assert sum(len(link["rows"]) for link in found["links"]) == len(model["transitions"])
    for i, a in enumerate(found["links"]):
        assert all(found["rows"][r]["end"] < a["x"] for r in a["rows"])
        assert all(a["lane"] != b["lane"] or a["to"] < b["from"] or b["to"] < a["from"] for b in found["links"][i + 1:])


def test_links_into_a_folded_state_end_at_it(tmp_path):
    model = anything(1)
    outer = next(k for k, s in model["states"].items() if s["type"] == "normal" and len(s["children"]) > 1)
    found = plan(model, tmp_path, [outer])
    row = next(r for r in found["rows"] if r["kind"] == "state" and r["state"] == outer)
    assert row["hidden"] > 0 and all(link["goal"] < len(found["rows"]) for link in found["links"])
