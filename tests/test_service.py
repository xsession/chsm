import json
import socket
import threading
import urllib.error
import urllib.request

import pytest
from machines import anything

from chsm import drawing, layout
from chsm.__main__ import main
from chsm.project import TARGETS
from chsm.server import make
from chsm.service import Service, ServiceError


@pytest.fixture
def place(tmp_path):
    model = anything(4)
    layout.arrange(model)
    drawing.write(tmp_path / "lamp.html", model)
    (tmp_path / "other.html").write_text("<html>no drawing</html>")
    return tmp_path


def test_files(place, tmp_path_factory):
    service = Service([place])
    assert service.call("list")["files"] == ["lamp.html"]
    found = service.call("open", {"path": "lamp.html"})
    assert found["name"] == "lamp" and len(found["model"]["states"]) > 3
    with pytest.raises(ServiceError, match="already there"):
        service.call("save", {"path": "lamp.html", "model": found["model"], "new": True})
    with pytest.raises(ServiceError, match="no drawing"):
        service.call("save", {"path": "other.html", "model": found["model"]})
    with pytest.raises(ServiceError, match="outside"):
        service.call("open", {"path": str(tmp_path_factory.mktemp("elsewhere") / "x.html")})
    assert service.page("../service.py") is None and service.page("main.html")


def test_the_machine(place):
    service = Service([place])
    model = service.call("open", {"path": "lamp.html"})["model"]
    assert not [p for p in service.call("check", {"model": model})["problems"] if p["level"] == "error"]
    for target in [*TARGETS, "qmodel"]:
        if target != "qmodel":
            assert service.call("generate", {"model": model, "name": "lamp", "target": target})["files"]
    run = service.call("simulate", {"model": model})
    again = service.call("send", {"id": run["id"], "signal": run["signals"][0], "answers": {run["guards"][0]: True}})
    assert again["active"] and again["log"]
    changed = service.call("edit", {"model": model, "command": {"do": "add_state", "title": "extra"}})
    assert changed["model"]["states"][changed["select"]]["title"] == "extra"
    with pytest.raises(ServiceError):
        service.call("edit", {"model": model, "command": {"do": "__class__"}})


def test_over_http(place):
    server = make(Service([place]))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    address = f"http://127.0.0.1:{server.server_port}/"

    def ask(name, data, **headers):
        request = urllib.request.Request(f"{address}api/{name}", json.dumps(data).encode(), {"Content-Type": "application/json", **headers})
        with urllib.request.urlopen(request, timeout=10) as answer:
            return json.load(answer)

    assert b"<html" in urllib.request.urlopen(address, timeout=10).read()
    assert ask("list", {})["files"] == ["lamp.html"]
    with pytest.raises(urllib.error.HTTPError) as error:
        ask("list", {}, Origin="http://example.com")
    assert error.value.code == 403
    events = urllib.request.urlopen(f"{address}api/events", timeout=10)
    port = ask("debug_start", {"port": 0})["port"]
    with socket.create_connection(("127.0.0.1", port), timeout=5) as machine:
        machine.sendall(b'{"type": "state", "active": ["s1"]}\n')
        seen = []
        while "DEBUG_UPDATE" not in "".join(seen):
            seen.append(events.readline().decode())
    assert '"active": ["s1"]' in "".join(seen)
    ask("debug_stop", {})
    server.shutdown()


def test_command_line(place, capsys, monkeypatch):
    monkeypatch.chdir(place)
    assert main(["generate", "lamp.html", "-t", "rust", "-o", "out"]) == 0 and (place / "out" / "lamp.rs").is_file()
    assert main(["generate", "lamp.html", "-o", "out"]) == 0
    mine = place / "out" / "lamp_functions.c"
    mine.write_text("mine")
    assert main(["generate", "lamp.html", "-o", "out"]) == 0 and mine.read_text() == "mine"
    assert main(["check", "lamp.html"]) == 0
    assert main(["new", "sensor", "."]) == 0 and main(["run", "sensor/inc/sensor.h"]) == 0
    assert main(["check", "other.html"]) == 1 and "no state machine" in capsys.readouterr().err
