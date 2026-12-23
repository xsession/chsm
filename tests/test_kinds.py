"""One drawing, two kinds of machine in C: simple (no library) and CRF-based."""
import json
import shutil
import subprocess
from pathlib import Path

import pytest
from machines import build

from chsm import drawing, newmodule
from chsm.__main__ import main
from chsm.check import check
from chsm.project import Project, generate, kind, missing, save
from chsm.service import Service

CRF = Path(__file__).resolve().parent.parent / "languages" / "c" / "c_rf"
STRICT = ["gcc", "-std=c11", "-Wall", "-Wextra", "-Werror"]


def lamp(**more):
    model = build({"off": ("", []), "on": ("", ["entry/ blink(self->count)"]), "*": ("", [])},
                  [("*", "off", ""), ("off", "on", "SWITCH"), ("on", "off", "SWITCH")],
                  code={"blink": "(uint16_t times)\nself->count = times + 1;"}, variables="uint16_t count = 1;")
    return {**model, **more}


def test_the_drawing_says_which_kind_it_is(tmp_path):
    path = tmp_path / "lamp.html"
    drawing.write(path, lamp(kind="crf"))
    assert kind(drawing.read(path)) == "crf"
    assert main(["generate", str(path)]) == 0
    assert "chsm_ctor" in (tmp_path / "lamp_functions.c").read_text()
    drawing.write(path, lamp(kind="simple"))
    assert main(["generate", str(path), "-o", str(tmp_path / "plain")]) == 0
    assert "chsm" not in (tmp_path / "plain" / "lamp.h").read_text()


def test_an_older_drawing_is_known_by_its_jobs_or_its_functions(tmp_path):
    model = lamp()
    model.pop("kind", None)
    assert kind(model) == "simple"
    assert kind(model, [{"template": "chsm_c_template.jinja"}]) == kind(model, [{"target": "crf"}]) == "crf"
    model["states"]["state_1"]["text"].append("TICK/ chsm_defer()")
    assert kind(model) == "crf" and kind({**model, "kind": "simple"}) == "simple"
    assert any("belongs to CRF" in p.message for p in check({**model, "kind": "simple"}))
    assert not any("CRF" in p.message for p in check({**model, "kind": "crf"}))


def test_what_is_the_users_stays_and_what_it_lacks_is_told(tmp_path):
    service = Service([tmp_path])
    model = lamp(kind="crf")
    first = service.call("write", {"model": model, "name": "lamp", "target": "crf", "folder": str(tmp_path)})
    assert len(first["written"]) == 4 and first["missing"] == {}
    (tmp_path / "lamp.h").write_text((tmp_path / "lamp.h").read_text() + "/* mine */\n")
    model["states"]["state_0"]["text"].append("TICK/ tock()")
    again = service.call("write", {"model": model, "name": "lamp", "target": "crf", "folder": str(tmp_path)})
    assert again["missing"] == {"lamp.h": ["TICK"], "lamp_functions.c": ["tock"]}
    assert "/* mine */" in (tmp_path / "lamp.h").read_text()


@pytest.mark.skipif(not shutil.which("gcc"), reason="gcc is not installed")
def test_a_state_and_a_signal_of_one_name_and_a_function_that_chooses(tmp_path):
    model = build({"off": ("", []), "on": ("", []), "pick(2)": ("", []), "*": ("", [])},
                  [("*", "off", ""), ("off", "pick(2)", "ON"), ("on", "off", "OFF [ready()]/ chsm_recall()")],
                  code={"pick": "(int which)\nreturn which > 1 ? LAMP_STATE_ON : LAMP_STATE_OFF;"})
    save(generate(model, "lamp", "crf"), tmp_path, "crf", "lamp")
    save(generate(model, "lamp", "c"), tmp_path / "plain", "c", "lamp")
    for folder, more in ((tmp_path, [f"-I{CRF / 'inc'}"]), (tmp_path / "plain", [])):
        for file in ("lamp.c", "lamp_functions.c"):
            done = subprocess.run([*STRICT, *more, "-c", file], cwd=folder, capture_output=True, text=True)
            # the simple machine has no chsm_recall(): it is one more function to write
            assert done.returncode == 0, done.stderr


@pytest.mark.skipif(not (shutil.which("gcc") and shutil.which("cmake")), reason="gcc or cmake is not installed")
@pytest.mark.parametrize("which", ["simple", "crf"])
def test_a_new_module_builds_and_passes_its_test(which, tmp_path):
    assert main(["new", "my-lamp", str(tmp_path), "--kind", which]) == 0
    made = tmp_path / "my_lamp"
    model = drawing.read(made / "doc" / "my_lamp.html")
    assert model["kind"] == which and not [p for p in check(model) if p.level == "error"]
    assert sorted(p.name for p in (made / "src").iterdir()) == ["my_lamp.c", "my_lamp_functions.c"] and (made / "inc" / "my_lamp.h").is_file()
    assert len(json.loads((made / ".chsm" / "settings.json").read_text())["my_lamp.h"]["jobs"]) == 1
    for command in (["cmake", "-S", ".", "-B", "build", "-DCMAKE_C_FLAGS=-Wall -Wextra -Werror", *([f"-DCRF_DIR={CRF}"] if which == "crf" else [])],
                    ["cmake", "--build", "build"], ["ctest", "--test-dir", "build", "--output-on-failure"]):
        done = subprocess.run(command, cwd=made, capture_output=True, text=True, timeout=120)
        assert done.returncode == 0, done.stdout + done.stderr
    mine = made / "src" / "my_lamp_functions.c"
    mine.write_text(mine.read_text() + "/* mine */\n")
    assert mine not in Project(made / "inc" / "my_lamp.h").run() and "/* mine */" in mine.read_text()


def test_the_driver_module_is_as_before(tmp_path):
    made = newmodule.create(tmp_path, "lm99")
    assert "chsm_c_template.jinja" in (made / ".chsm" / "settings.json").read_text() and (made / "test" / "tsrc" / "main.c").is_file()
    with pytest.raises(ValueError):
        newmodule.create(tmp_path, "other", "nothing")
