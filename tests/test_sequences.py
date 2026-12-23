"""Saved test sequences: recorded, repeated, reported, and what they went through."""
import json
import xml.etree.ElementTree as ET

import pytest
from machines import anything, build

from chsm import drawing, edit, sequences
from chsm.__main__ import main
from chsm.sequences import SequenceError
from chsm.service import Service, ServiceError
from chsm.simulate import Simulator


def lamp():
    return build({"off": ("", ["entry/ dark()"]), "on": ("", ["entry/ blink()", "TICK/ count()"]), "*": ("", [])},
                 [("*", "off", ""), ("off", "on", "SWITCH [power()]"), ("on", "off", "SWITCH"), ("on", "off", "BREAK")],
                 code={"count": "self->ticks++;"}, variables="uint16_t ticks = 0;")


def recorded(model, name="by hand"):
    run = Simulator(model)
    run.start()
    run.send("SWITCH")                                    # no power
    run.answers["power()"] = True
    for signal in ("SWITCH", "TICK", "SWITCH"):
        run.send(signal)
    return sequences.record(run, name)


def test_a_run_becomes_a_test():
    model = lamp()
    test = recorded(model)
    assert [s["state"] for s in test["steps"]] == ["off", "off", "on", "on", "off"]
    assert test["steps"][2]["yes"] == ["power()"] and test["steps"][2]["calls"] == ["blink()"]
    model["tests"] = json.loads(json.dumps([test]))
    result = sequences.run_all(model)
    assert not result["failed"] and not result["states"]["missing"]
    assert result["transitions"] == {"all": 3, "missing": ["trans_3"]}          # the arrow from the dot is not counted
    assert sequences.label(model, "trans_3") == "on → off: BREAK"


def test_a_change_of_the_machine_is_found_where_it_begins():
    model = lamp()
    model["tests"] = [recorded(model)]
    model["code"]["count"] = "self->ticks += 2;"
    result = sequences.run_all(model)
    assert result["failed"] == 1 and result["tests"][0]["step"] == 3 and "ticks is 2, not 1" in result["tests"][0]["message"]
    assert len(result["states"]["missing"]) == 2                                # a failing test covers nothing
    model["tests"][0]["compare"] = "state"
    assert not sequences.run_all(model)["failed"]
    model["tests"][0]["compare"] = "all"
    model["tests"][0] = sequences.expect(model, model["tests"][0])
    assert not sequences.run_all(model)["failed"]


def test_events_that_are_gone_and_broken_code_fail():
    model = lamp()
    model["tests"] = [recorded(model), {"name": "empty", "steps": []}]
    model["transitions"]["trans_1"]["label"] = "PRESS"
    model["transitions"]["trans_2"]["label"] = "PRESS"
    result = sequences.run_all(model)
    assert result["failed"] == 2 and "no event SWITCH" in result["tests"][0]["message"] and "no steps" in result["tests"][1]["message"]


def test_a_click_on_a_transition_is_repeated_as_its_event():
    model = lamp()
    run = Simulator(model)
    run.start()
    run.fire("trans_1")                                   # power() says no, the click takes it all the same
    test = sequences.record(run, "click")
    assert test["steps"][1]["send"] == "SWITCH" and test["steps"][1]["yes"] == ["power()"] and test["steps"][1]["state"] == "on"
    model["code"]["power"] = "return false;"              # now the drawing decides, and it never does
    run = Simulator(model)
    run.start()
    run.fire("trans_1")
    with pytest.raises(SequenceError, match="power"):
        sequences.record(run, "click")


def test_a_renamed_state_keeps_its_tests():
    model = lamp()
    model["tests"] = [recorded(model)]
    key = next(k for k, s in model["states"].items() if s["title"] == "on")
    edit.apply(model, {"do": "rename", "state": key, "title": "bright"})
    assert not sequences.run_all(model)["failed"]


@pytest.mark.parametrize("seed", range(25))
def test_any_machine_repeats_its_run(seed):
    model = anything(seed)
    run = Simulator(model, {"g0()": True})
    run.start()
    for signal in [*run.signals, *run.signals]:
        run.answers["g1()"] = not run.answers.get("g1()")
        run.send(signal)
    test = sequences.record(run, "random")
    result = sequences.run(model, test)
    assert result["ok"], result["message"]
    assert test["steps"][-1]["state"] == run.view()["state"]


def test_the_service_and_the_file(tmp_path):
    service, model = Service([tmp_path]), lamp()
    run = service.call("simulate", {"model": model})
    service.call("send", {"id": run["id"], "signal": "SWITCH", "answers": {"power()": True}})
    model["tests"] = [service.call("record", {"id": run["id"], "name": " on "})["test"]]
    assert model["tests"][0]["name"] == "on" and not service.call("test", {"model": model})["failed"]
    with pytest.raises(ServiceError, match="name"):
        service.call("record", {"id": run["id"], "name": " "})
    drawing.write(tmp_path / "lamp.html", model)
    assert drawing.read(tmp_path / "lamp.html")["tests"] == model["tests"]


def test_the_command(tmp_path, capsys):
    good, bad, none = lamp(), lamp(), lamp()
    good["tests"], bad["tests"] = [recorded(good)], [recorded(bad, "a < b")]
    bad["code"]["count"] = ""
    for name, model in (("good", good), ("bad", bad), ("none", none)):
        drawing.write(tmp_path / f"{name}.html", model)
    report = tmp_path / "out" / "chsm.xml"
    assert main(["test", str(tmp_path / "good.html")]) == 0
    assert "transitions 2 of 3" in capsys.readouterr().out
    assert main(["test", str(tmp_path / "good.html"), "--transitions", "80"]) == 1
    assert main(["test", str(tmp_path / "none.html")]) == 1                     # nothing was tested
    assert main(["test", str(tmp_path / "good.html"), str(tmp_path / "bad.html"), "--junit", str(report)]) == 1
    suites = ET.parse(report).getroot()
    assert [(s.get("name"), s.get("tests"), s.get("failures")) for s in suites] == [("good", "1", "0"), ("bad", "1", "1")]
    assert suites[1][0].get("name") == "a < b" and suites[1][0].find("failure") is not None
