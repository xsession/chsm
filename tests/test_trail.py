"""The statistics of a running machine, run by node."""
import json
import shutil
import subprocess
from pathlib import Path

import pytest
from machines import build

from chsm.live import moves
from chsm.project import machine

MODULE = Path(__file__).resolve().parent.parent / "chsm" / "web" / "modules" / "trail.js"
pytestmark = pytest.mark.skipif(not shutil.which("node"), reason="node is not installed")


def node(tmp_path, body, transitions):
    model = build({"a": ("", []), "b": ("", []), "c": ("", []), "*": ("", [])}, [("*", "a", ""), *transitions])
    (tmp_path / "trail.mjs").write_text(MODULE.read_text())
    (tmp_path / "run.mjs").write_text(f"import {{ Trail, reading, seconds }} from './trail.mjs';\nconst map = {json.dumps(moves(machine(model)))}, trail = new Trail(map);\n"
                                      "const ids = (from, signal, to) => map.moves[`${from} ${signal} ${to}`];\nconst known = (n) => map.numbers.includes(n);\n"
                                      "const show = (h) => ({ span: h.span, states: Object.fromEntries(h.states), transitions: [...h.transitions.values()] });\n" + body)
    return json.loads(subprocess.run(["node", "run.mjs"], cwd=tmp_path, check=True, capture_output=True, text=True).stdout)


WAYS = [("a", "b", "GO"), ("b", "a", "BACK"), ("b", "c", "ON"), ("c", "c", "AGAIN"), ("c", "a", "[late()]")]


def test_average_and_recent(tmp_path):
    out = node(tmp_path, """
trail.move(10, 'a'); trail.move(16, 'b', { from: 'a', signal: 'GO' }); trail.move(18, 'a', { from: 'b', signal: 'BACK' }); trail.tick(20);
console.log(JSON.stringify([show(trail.heat()), show(trail.heat(3)), show(trail.heat(1))]));""", WAYS)
    whole, three, one = out
    assert whole["span"] == 10 and whole["states"] == {"a": {"time": 8, "visits": 2, "share": 0.8}, "b": {"time": 2, "visits": 1, "share": 0.2}}
    assert whole["transitions"] == [1, 1]
    assert three["states"]["a"]["time"] == 2 and three["states"]["b"] == {"time": 1, "visits": 0, "share": pytest.approx(1 / 3)} and three["transitions"] == [1]
    assert one["states"] == {"a": {"time": 1, "visits": 0, "share": 1}} and one["transitions"] == []


def test_which_transition_it_was(tmp_path):
    out = node(tmp_path, """
const one = (from, signal, to) => JSON.stringify(trail.along(from, signal, to));
console.log(JSON.stringify([one('a', 'GO', 'b') === JSON.stringify(ids('a', 'GO', 'b')), one('a', '-', 'b') === one('a', 'GO', 'b'), one('c', 'TICK', 'a') === JSON.stringify(ids('c', '', 'a')),
  one('a', 'TICK', 'a'), one('c', 'AGAIN', 'c') === JSON.stringify(ids('c', 'AGAIN', 'c')), one('c', '-', 'c'), one('a', '-', 'c')]));""", WAYS)
    assert out == [True, True, True, "[]", True, "[]", "[]"]


def test_messages(tmp_path):
    out = node(tmp_path, """
console.log(JSON.stringify([reading({ type: 'value', value: 1 }, map, known), reading({ type: 'value', value: 134217985, name: 'lamp_c' }, map, known), reading({ type: 'value', value: 9 }, map, known) || 'none',
  reading({ type: 'state', active: ['outer', 'b'] }, map, known), reading({ type: 'handled', in: 'lamp_a', signal: 'GO' }, map, known), reading({ type: 'handled', in: 'lamp_a', signal: 'TICK' }, map, known),
  reading({ type: 'move', from: '-', signal: '-', to: 'zz' }, map, known), seconds(0.0123), seconds(90), seconds(600)]));""", WAYS)
    assert out == [{"to": "b"}, {"to": "c"}, "none", {"to": "b"}, {"from": "a", "signal": "GO", "to": "b"}, {"to": "a"}, None, "12.3 ms", "90.0 s", "10.0 min"]


def test_a_second_run_begins_anew(tmp_path):
    assert node(tmp_path, "trail.move(100, 'a'); trail.move(105, 'b'); trail.move(0, 'a'); trail.tick(2); console.log(JSON.stringify(show(trail.heat())));", WAYS)["states"] == {"a": {"time": 2, "visits": 1, "share": 1}}
