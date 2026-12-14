import json
import os
import socket
import threading
import time
import urllib.error
import urllib.request

import pytest
from machines import anything, build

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
    port = ask("live_start", {"source": "listen", "options": {"port": 0}})["options"]["port"]
    with socket.create_connection(("127.0.0.1", port), timeout=5) as machine:
        machine.sendall(b'noise @lamp off SWITCH on\r\n')
        seen = []
        while '"move"' not in "".join(seen):
            seen.append(events.readline().decode())
    assert '"signal": "SWITCH", "to": "on"' in "".join(seen)
    ask("live_stop", {})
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


def test_a_closed_page_gives_the_port_back(place, monkeypatch):
    monkeypatch.setattr("chsm.service.LINGER", 0.05)
    service = Service([place])
    page = service.events()
    assert next(page)[0]["type"] == "status"
    service.call("live_start", {"source": "listen", "options": {"port": 0}})
    with pytest.raises(ServiceError, match="in use|normally permitted"):
        Service([place]).call("live_start", {"source": "listen", "options": {"port": service.live.options["port"]}})
    page.close()
    for _ in range(100):
        if service.live is None:
            return
        time.sleep(0.02)
    raise AssertionError("still connected")


def test_reads_the_state_through_openocd(place):
    """A stand-in for OpenOCD's Tcl port: the value changes from read to read."""
    values, asked = iter([0, 0, 1, 1, 0]), []

    def openocd(listener):
        client, _ = listener.accept()
        with client:
            while command := client.recv(100):
                asked.append(command)
                client.sendall(f"{next(values, 0):#x}".encode() + b"\x1a")
    service, heard = Service([place]), []
    with socket.create_server(("127.0.0.1", 0)) as listener:
        threading.Thread(target=openocd, args=(listener,), daemon=True).start()
        page = service.events()
        next(page)
        service.call("live_start", {"source": "openocd", "options": {"variable": "0x20000010", "offset": "4", "host": "127.0.0.1", "port": str(listener.getsockname()[1]), "period": "1"}})
        while len(heard) < 3:
            heard += [m["value"] for m in next(page) if m["type"] == "value"]
        service.close()
    assert heard == [0, 1, 0] and asked[0] == b"read_memory 0x20000014 8 1\x1a"


@pytest.mark.skipif(os.name != "posix", reason="no pseudo terminals")
def test_reads_a_serial_port(place):
    pytest.importorskip("serial")
    chip, port = os.openpty()
    service = Service([place])
    page = service.events()
    next(page)
    service.call("live_start", {"source": "serial", "options": {"device": os.ttyname(port), "baud": "115200"}})
    os.write(chip, b"boot\r\n@lamp - - off\r\n@lamp off SWI")
    os.write(chip, b"TCH on 12.5\r\n")
    heard = []
    while len(heard) < 2:
        heard += [m for m in next(page) if m["type"] == "move"]
    assert heard[1] == {"type": "move", "machine": "lamp", "from": "off", "signal": "SWITCH", "to": "on", "t": 12.5}
    assert service.call("live_send", {"text": "SWITCH"}) == {"sent": True} and os.read(chip, 100).strip() == b"SWITCH"
    service.close()


def test_fire():
    """A click takes a transition, whatever its guard says; only one that leaves the present state."""
    service = Service()
    model = build({"a": ("", ["entry/ hi()"]), "*a": ("a", []), "b": ("a", []), "c": ("", []), "*": ("", [])},
                  [("*", "a", ""), ("*a", "b", ""), ("a", "c", "GO [never()]/ act()"), ("c", "a", "BACK"), ("b", "c", "[later()]")])
    ways = {t["label"]: key for key, t in model["transitions"].items()}
    run = service.call("simulate", {"model": model})
    assert run["state"] == "b" and run["ways"] == {ways["GO [never()]/ act()"]: "GO", ways["[later()]"]: ""}
    assert service.call("send", {"id": run["id"], "signal": "GO"})["state"] == "b"                # the guard says no
    with pytest.raises(ServiceError, match="cannot be taken from b"):
        service.call("fire", {"id": run["id"], "transition": ways["BACK"]})
    there = service.call("fire", {"id": run["id"], "transition": ways["GO [never()]/ act()"]})
    assert there["state"] == "c" and there["transition"] == ways["GO [never()]/ act()"] and {"act"} <= {e["name"] for e in there["log"]}
    assert service.call("fire", {"id": run["id"], "transition": ways["BACK"]})["state"] == "b"
    assert service.call("fire", {"id": run["id"], "transition": ways["[later()]"]})["state"] == "c"


def test_debugger():
    """What vscode-debug/ tells, and what a click sends back."""
    from chsm.live import value
    assert [value(t) for t in ("LAMP_STATE_ON", "lamp::State::On", "1 '\\001'", "(void *) 0x8000155 <lamp_s_on+1>", "{int (void)} 0x155 <on>", "<optimized out>")] == [
        {"type": "value", "name": "LAMP_STATE_ON"}, {"type": "value", "name": "On"}, {"type": "value", "value": 1},
        {"type": "value", "name": "lamp_s_on"}, {"type": "value", "name": "on"}, {}]
    service = Service()
    assert service.call("live_feed", {"messages": []}) == {"live": 0}
    service.call("live_start", {"source": "debugger"})
    events = service.events()
    assert next(events)[0]["connected"] is False
    begun = service.call("live_feed", {"t": 2.5, "running": False, "messages": [{"type": "read", "machine": "lamp", "text": "LAMP_STATE_ON"}, {"type": "text", "text": "@lamp on SWITCH off", "machine": "l1"}]})
    status, read, move = next(events)
    assert status["connected"] and status["now"] == 2.5 and read == {"t": 2.5, "type": "value", "machine": "lamp", "name": "LAMP_STATE_ON"}
    assert move["machine"] == "l1" and move["to"] == "off"
    assert service.call("live_send", {"text": "@lamp SWITCH"}) == {"sent": True}
    assert service.call("live_feed", {"messages": []}) == {"live": begun["live"], "send": ["@lamp SWITCH"]}
    service.call("live_feed", {"messages": [], "t": 3, "running": True, "ended": True})
    assert service.live.clock() == 3
    events.close()
    service.close()
