"""What a running machine reports, from a real system or an emulated one.

One line of text per event is enough; other text between the lines does no harm:

    @lamp off SWITCH on            machine, state before, signal, state after; a fifth word is the time in seconds
    @lamp SWITCH                   to the machine: handle this event (the generated lamp_command() does)
    @lamp - - off                  it began; "-" also stands for a signal that is not known

Understood as well: lines of JSON, {"type": "state", "active": ["off"]}, {"type": "variables", "vars": {...}},
{"type": "event", "name": ...}, {"type": "state_change", "module", "from", "to", "signal"}, {"type": "reset"}; and the log of
the CRF templates with ``debug_prefix``, ``lamp_s_off --SWITCH-->``.

A source brings the lines, or reads the variable that holds the state out of the memory of a system that reports nothing.
A host program can add sources of its own to ``Service.sources``.
"""
from __future__ import annotations

import itertools
import json
import re
import socket
import struct
import threading
import time
from pathlib import Path
from typing import Any, Callable

PORT = 9999
_MOVE = re.compile(r"@(\S+)\s+(\S+)\s+(\S+)\s+(\S+)(?:\s+(\d+(?:\.\d*)?(?:[eE][-+]?\d+)?))?\s*$")
_CRF = re.compile(r"(\S+) --(\S+)-->\s*$")


class LiveError(ValueError):
    pass


def parse(line: str) -> dict[str, Any] | None:
    """The message in a line of text, or None. Moves: {"type": "move", "machine", "from", "signal", "to", ["t"]}."""
    line = line.strip("\r\n \0")
    at = line.find("@")
    if at >= 0 and (found := _MOVE.match(line, at)):
        message = {"type": "move", "machine": found[1], "from": found[2], "signal": found[3], "to": found[4]}
        return {**message, "t": float(found[5])} if found[5] else message
    if line.startswith("{"):
        try:
            message = json.loads(line)
        except json.JSONDecodeError:
            return None
        if message.get("type") == "state_change":
            return {"type": "move", "machine": str(message.get("module", "")), "from": str(message.get("from") or "-"),
                    "signal": str(message.get("signal") or "-"), "to": str(message.get("to") or "-")}
        return message if isinstance(message.get("type"), str) else None
    if found := _CRF.search(line):
        return {"type": "handled", "in": found[1], "signal": found[2]}
    return None


class Source:
    """Brings messages. ``fields``: what the user is asked, (name, title, default, hint); numbers stay numbers."""
    title = ""
    fields: tuple[tuple[str, str, Any, str], ...] = ()

    def __init__(self, report: Callable[[dict], None], status: Callable[..., None], options: dict[str, Any]):
        self.report, self.status = report, status
        self.options = {name: default for name, _, default, _ in self.fields}
        for name, value in options.items():
            if name in self.options and value not in (None, ""):
                kind = type(self.options[name])
                self.options[name] = kind(value) if kind in (int, float) else str(value)
        self.stopped = threading.Event()
        self.began = time.monotonic()

    def start(self) -> None:
        raise NotImplementedError

    def stop(self) -> None:
        self.stopped.set()

    def clock(self) -> float:
        """The time of the system in seconds; an emulator's own."""
        return time.monotonic() - self.began

    def send(self, text: str) -> bool:
        return False

    def line(self, text: str) -> None:
        if message := parse(text):
            message.setdefault("t", self.clock())
            self.report(message)

    def _thread(self, work: Callable[[], None]) -> None:
        def run() -> None:
            try:
                work()
            except (OSError, ValueError, TypeError) as error:     # TypeError: a serial port closed while it is read
                if not self.stopped.is_set():
                    self.status(connected=False, error=str(error))
        threading.Thread(target=run, daemon=True, name=f"chsm live: {self.title}").start()

    def _lines(self, read: Callable[[], bytes]) -> None:
        """Until ``read`` gives nothing more."""
        rest = b""
        while not self.stopped.is_set() and (data := read()):
            *lines, rest = (rest + data).split(b"\n")
            rest = rest[-4096:]
            for text in lines:
                self.line(text.decode("utf-8", "replace"))


class Listen(Source):
    title = "A program connects to this port"
    fields = (("port", "Port", PORT, "TCP, on this computer"),)
    _listener = _client = None

    def start(self) -> None:
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            listener.bind(("127.0.0.1", self.options["port"]))
        except OSError:
            listener.close()
            raise
        listener.listen(1)
        self._listener, self.options["port"] = listener, listener.getsockname()[1]
        self.status(connected=False)
        self._thread(self._serve)

    def _serve(self) -> None:
        while not self.stopped.is_set():
            self._client, _ = self._listener.accept()
            self.status(connected=True)
            try:
                self._lines(lambda: self._client.recv(65536))
            except OSError:
                pass
            self._client.close()
            self._client = None
            if not self.stopped.is_set():
                self.status(connected=False)

    def send(self, text: str) -> bool:
        return _send(self._client, text)

    def stop(self) -> None:
        super().stop()
        _close(self._client, self._listener)


class Connect(Source):
    title = "Serial port over the network, emulated UART"
    fields = (("host", "Host", "localhost", ""), ("port", "Port", 3456, "Renode's socket terminal, ser2net, OpenOCD's RTT server"))
    _socket = None

    def start(self) -> None:
        self._socket = socket.create_connection((self.options["host"], self.options["port"]), timeout=5)
        self._socket.settimeout(None)
        self.status(connected=True)

        def work() -> None:
            self._lines(lambda: self._socket.recv(65536))
            if not self.stopped.is_set():
                self.status(connected=False, error="the other side closed the connection")
        self._thread(work)

    def send(self, text: str) -> bool:
        return _send(self._socket, text)

    def stop(self) -> None:
        super().stop()
        _close(self._socket)


class Serial(Source):
    title = "Serial port"
    fields = (("device", "Port", "", "/dev/ttyUSB0, COM3"), ("baud", "Baud", 115200, ""))
    _port = None

    @staticmethod
    def found() -> list[str]:
        try:
            from serial.tools import list_ports
        except ImportError:
            return []
        return sorted(p.device for p in list_ports.comports())

    def start(self) -> None:
        try:
            import serial
        except ImportError:
            raise LiveError("serial ports need pyserial: pip install pyserial") from None
        if not self.options["device"]:
            raise LiveError("which serial port? " + (", ".join(self.found()) or "none was found"))
        self._port = serial.Serial(self.options["device"], self.options["baud"], timeout=0.05)
        self.status(connected=True)

        def work() -> None:
            rest = b""
            while not self.stopped.is_set():
                *lines, rest = (rest + self._port.read(max(1, self._port.in_waiting))).split(b"\n")
                rest = rest[-4096:]
                for text in lines:
                    self.line(text.decode("utf-8", "replace"))
        self._thread(work)

    def send(self, text: str) -> bool:
        if self._port is None:
            return False
        self._port.write(text.encode() + b"\n")
        return True

    def stop(self) -> None:
        super().stop()
        if self._port is not None:
            self._port.close()


class OpenOcd(Source):
    """Reads the state while the processor runs. What is shorter than one period is not seen, and no signals are."""
    title = "State variable, read by OpenOCD"
    fields = (("elf", "Program (ELF)", "", "the file that runs on the chip"), ("variable", "Machine", "", "name of the variable, or an address"),
              ("offset", "Offset", 0, "of the state in it: 0 for the plain C of CHSM"), ("size", "Bytes", 1, "1, 2 or 4; 4 for CRF, whose state is a function"),
              ("host", "Host", "localhost", ""), ("port", "Port", 6666, "tcl_port of OpenOCD"), ("period", "Period, ms", 20, ""))
    _socket = None

    def start(self) -> None:
        self.memory = Memory(self.options["elf"], self.options["variable"], self.options["offset"], self.options["size"])
        self._socket = socket.create_connection((self.options["host"], self.options["port"]), timeout=5)
        self._read()                                      # a wrong address is told at once
        self.status(connected=True)

        def work() -> None:
            while not self.stopped.wait(self.options["period"] / 1000):
                if message := self.memory.seen(self._read()):
                    self.report({**message, "t": self.clock()})
        self._thread(work)

    def _read(self) -> int:
        self._socket.sendall(f"read_memory {self.memory.address:#x} {self.memory.size * 8} 1\x1a".encode())
        answer = b""
        while not answer.endswith(b"\x1a"):
            data = self._socket.recv(4096)
            if not data:
                raise LiveError("OpenOCD closed the connection")
            answer += data
        try:
            return int(answer[:-1].split()[0], 0)
        except (ValueError, IndexError):
            raise LiveError(f"OpenOCD: {answer[:-1].decode(errors='replace').strip() or 'no answer'}") from None

    def stop(self) -> None:
        super().stop()
        _close(self._socket)


class Debugger(Source):
    """A debugger that follows the program tells what it reads (``Service.do_live_feed``); vscode-debug/ does. The time is
    that of the program: it stands still while the program does."""
    title = "Debug session in VS Code (cortex-debug)"
    _count = itertools.count(1)

    def start(self) -> None:
        self.number, self._at, self._since = next(self._count), 0.0, None
        self.wanted: list[str] = []
        self.status(connected=False)

    def clock(self) -> float:
        return self._at + (time.monotonic() - self._since if self._since is not None else 0.0)

    def send(self, text: str) -> bool:
        self.wanted.append(text)
        return True

    def feed(self, messages: list[dict[str, Any]], at: float, running: bool, ended: bool) -> None:
        self.status(connected=not ended)
        for message in messages:
            if message.get("type") == "read":              # {"machine", "text"}: how the debugger shows the state
                message = {"machine": message.get("machine", ""), **value(str(message.get("text", "")))}
            elif message.get("type") == "text":
                message = {**(parse(str(message.get("text", ""))) or {}), **({"machine": message["machine"]} if message.get("machine") else {})}
            if message and message.get("type"):
                self.report({"t": at, **message})
        self._at, self._since = at, time.monotonic() if running and not ended else None


def value(text: str) -> dict[str, Any]:
    """The state in a value as GDB or LLDB writes it: ``LAMP_STATE_ON``, ``lamp::State::On``, ``1 '\\001'``, or the address
    of the function of a state, ``0x8000155 <lamp_s_on>``. Empty when there is none."""
    if found := re.search(r"<([A-Za-z_][\w.:$]*)(?:\(.*?\))?(?:\+\d+)?>", text):
        return {"type": "value", "name": found[1].split("::")[-1]}
    if found := re.match(r"\s*(?:\([^)]*\)\s*)?(0x[0-9a-fA-F]+|\d+)\b", text):
        return {"type": "value", "value": int(found[1], 0)}
    if found := re.fullmatch(r"\s*(?:\w+::)*([A-Za-z_]\w*)\s*", text):
        return {"type": "value", "name": found[1]}
    return {}


SOURCES: dict[str, type[Source]] = {"serial": Serial, "connect": Connect, "listen": Listen, "openocd": OpenOcd, "debugger": Debugger}


class Memory:
    """Where the state of a machine is in a program, and what its value says: the number of a state in the generated
    enumeration, or the address of the function of a state (CRF)."""

    def __init__(self, elf: str, variable: str, offset: int = 0, size: int = 1):
        if size not in (1, 2, 4):
            raise LiveError("the state has 1, 2 or 4 bytes")
        if not variable:
            raise LiveError("which variable is the machine?")
        self.names: dict[int, str] = {}
        variables: dict[str, int] = {}
        if elf:
            variables, self.names = symbols(Path(elf).expanduser())
        if variable in variables:
            base = variables[variable]
        else:
            try:
                base = int(variable, 0)
            except ValueError:
                near = [n for n in variables if variable.lower() in n.lower()][:8]
                raise LiveError(f"{Path(elf).name or 'without a program file, the address is needed;'} has no variable {variable}"
                                + (f"; perhaps {', '.join(near)}" if near else "")) from None
        self.address, self.size, self.variable, self.last = base + offset, size, variable, None

    def seen(self, value: int) -> dict[str, Any] | None:
        """The message for a value that was read; None while it stays the same."""
        if value == self.last:
            return None
        self.last = value
        name = self.names.get(value) or self.names.get(value & ~1) if self.size == 4 else None
        return {"type": "value", "machine": self.variable, "value": value, **({"name": name} if name else {})}


def symbols(path: Path) -> tuple[dict[str, int], dict[int, str]]:
    """The variables {name: address} and functions {address: name} of an ELF file."""
    data = path.read_bytes()
    if data[:4] != b"\x7fELF":
        raise LiveError(f"{path.name} is no ELF file")
    wide, order = data[4] == 2, "<" if data[5] == 1 else ">"
    table, entry, count = (*struct.unpack_from(order + "Q", data, 0x28), *struct.unpack_from(order + "HH", data, 0x3A)) if wide else \
        (*struct.unpack_from(order + "I", data, 0x20), *struct.unpack_from(order + "HH", data, 0x2E))
    sections = [struct.unpack_from(order + ("IIQQQQIIQQ" if wide else "10I"), data, table + i * entry) for i in range(count)]
    variables: dict[str, int] = {}
    functions: dict[int, str] = {}
    for _, kind, _, _, offset, size, link, *_ in sections:
        if kind != 2:
            continue
        step, names = 24 if wide else 16, sections[link][4]
        for at in range(offset, offset + size, step):
            if wide:
                name, info, _, _, value, _ = struct.unpack_from(order + "IBBHQQ", data, at)
            else:
                name, value, _, info, _, _ = struct.unpack_from(order + "IIIBBH", data, at)
            if info & 15 not in (1, 2) or not name:
                continue
            text = data[names + name:data.index(b"\0", names + name)].decode("utf-8", "replace")
            if info & 15 == 1:
                variables[text] = value
            else:
                functions[value & ~1] = text
    return variables, functions


def moves(data: dict) -> dict[str, Any]:
    """What a movement means in a drawing, from its flattened machine (project.machine): {"from signal to": [transition]},
    ``to`` is "?" where a function chooses; the signal is "" for what is tried after every event. ``numbers``: the states as
    the generated enumeration counts them."""
    found: dict[str, list[str]] = {}

    def add(state: str, signal: str, guard: dict) -> None:
        if guard.get("transition"):                       # without a target: back to the same state
            to = "?" if guard.get("target_type") == "call" else guard["target_title"] or state
            known = found.setdefault(f"{state} {signal} {to}", [])
            if guard["transition"] not in known:
                known.append(guard["transition"])
    leaves = sorted((s for s in data["states"].values() if s["type"] == "normal"), key=lambda s: s["num"])
    for state in leaves:
        for signal, entry in state["signals"].items():
            for guard in entry["guards"].values():
                add(state["title"], signal, guard)
        for guard in state["guards"].values():
            add(state["title"], "", guard)
    begin = data["states"]["__top__"]["sys_signals"]["init"]
    add("-", "-", {**begin, "target": True})
    return {"moves": found, "numbers": [s["title"] for s in leaves]}


def _send(to: socket.socket | None, text: str) -> bool:
    try:
        to.sendall((text + "\n").encode())
    except (OSError, AttributeError):
        return False
    return True


def _close(*sockets: socket.socket | None) -> None:
    for part in sockets:
        if part is not None:
            try:
                part.shutdown(socket.SHUT_RDWR)           # wakes the thread that waits in it
            except OSError:
                pass
            part.close()
