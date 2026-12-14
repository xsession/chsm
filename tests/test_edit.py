import copy
import random
from pathlib import Path

import pytest
from machines import anything

from chsm import drawing, edit, layout, qmodel
from chsm.check import check
from chsm.convert import from_qmodel, to_qmodel
from chsm.simulate import Simulator

HERE = Path(__file__).resolve().parent


def sound(model):
    """Every reference leads somewhere, both ways, and transitions begin and end at their states."""
    states, connectors = model["states"], model["connectors"]
    for key, state in states.items():
        assert all(states[c]["parent"] == key for c in state["children"]), key
        assert key == "__top__" or key in states[state["parent"]]["children"]
        assert all(connectors[c]["parent"] == key for c in state["connectors"])
    for key, t in model["transitions"].items():
        for end, at in (("start", 0), ("end", -1)):
            c = connectors[t[end]]
            assert c["transition"] == key and t[end] in states[c["parent"]]["connectors"]
            assert list(t["vertices"][at]) == layout.anchor(model, t[end])
        assert len(t["vertices"]) >= 4
        assert all(a[0] == b[0] or a[1] == b[1] for a, b in zip(t["vertices"], t["vertices"][1:])), t["vertices"]
    assert len(connectors) == 2 * len(model["transitions"])
    for key, state in states.items():
        if state["type"] == "normal":
            outside = layout.box(states[state["parent"]])
            x1, y1, x2, y2 = layout.box(state)
            assert state["parent"] == "__top__" or (x1 >= outside[0] and y1 >= outside[1] and x2 <= outside[2] and y2 <= outside[3]), state["title"]


@pytest.mark.parametrize("seed", range(6))
def test_many_edits_leave_a_sound_drawing(seed):
    r, model = random.Random(seed), drawing.empty()
    for step in range(60):
        normal = [k for k, s in model["states"].items() if s["type"] == "normal"]
        command = {"do": "add_state", "parent": r.choice(["__top__", *normal])}
        if len(normal) > 2:
            state, other, transitions = r.choice(normal), r.choice(normal), list(model["transitions"])
            command = r.choice([command, {"do": "add_transition", "start": state, "end": other, "label": f"E{step}"},
                                {"do": "set_parent", "state": state, "parent": other}, {"do": "indent", "state": state}, {"do": "outdent", "state": state},
                                {"do": "retarget", "transition": r.choice(transitions), "end": other}, {"do": "delete_transition", "transition": r.choice(transitions)},
                                {"do": "to_internal", "transition": r.choice(transitions)}, {"do": "set_row", "state": state, "line": 99, "text": f"X{step}/ {{f();\ng()}}"},
                                {"do": "to_external", "state": state, "line": 2, "end": other}, {"do": "move", "state": state, "by": r.choice([1, -1])},
                                {"do": "move", "transition": r.choice(transitions), "by": 1}, {"do": "set_initial", "state": state},
                                *([{"do": "delete_state", "state": state}] if len(normal) > 8 else [])])
        before = copy.deepcopy(model)
        try:
            edit.apply(model, command)
        except drawing.DrawingError:
            assert model == before, command
        try:
            sound(model)
        except AssertionError as error:
            raise AssertionError(f"step {step}, {command}: {error}") from error
    assert not [p for p in check(model) if "initial state" in p.message and p.level == "error"]


def test_the_drawing_can_be_read_again(tmp_path):
    model = anything(3)
    layout.arrange(model)
    sound(model)
    drawing.write(tmp_path / "a.html", model)
    assert drawing.read(tmp_path / "a.html") == model


@pytest.mark.parametrize("seed", range(5))
def test_qmodel_and_back(seed):
    model = anything(seed + 20)
    for key, t in list(model["transitions"].items()):     # QModel has no transitions without a signal
        if t["label"].strip().startswith("["):
            edit._unlink(model, key)
    for state in model["states"].values():
        state["text"] = [row for row in state["text"] if not row.startswith(("[", "init"))]
    text = to_qmodel(model, "thing")
    assert not [p for p in qmodel.check(qmodel.parse(text)) if p.error]
    again, _warnings = from_qmodel(text)
    sound(again)
    calls = lambda s: [e["name"] for e in s.log if e["kind"] == "state"]                    # noqa: E731
    a, b = Simulator(model, constants={"LIMIT": 0}), Simulator(again, constants={"LIMIT": 0})
    r = random.Random(seed)
    for s in (a, b):
        s.start()
    for _ in range(40):
        signal = r.choice(a.signals)
        a.send(signal), b.send(signal)
        assert a.view()["state"] == b.view()["state"]
    assert calls(a) == calls(b)


def test_a_toaster_oven_from_qmodel():
    model, warnings = from_qmodel((HERE / "toaster-oven.qmodel").read_text())
    assert any("history" in w for w in warnings)
    s = Simulator(model, constants={"BSP_TICKS_PER_SEC": 100, "TIMEOUT_SIG": 4}, host=lambda name, parameters: 190.0 if name == "BSP_temperature" else 0)
    s.start()
    for signal, state, heater in (("BAKE", "baking", True), ("TIMEOUT", "baking", False), ("OPEN", "open", False), ("CLOSE", "off", False), ("TOAST", "toasting", True)):
        s.send(signal)
        assert (s.view()["state"], bool(s.variables["heater"])) == (state, heater), signal
