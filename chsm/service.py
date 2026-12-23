"""What the editor page asks for, as one call: ``Service.call(name, data) -> dict``. No web server in here: chsm/server.py
serves it alone, and a host program (the Lab of embeddyn) can serve it under an address of its own.
"""
from __future__ import annotations

import itertools
import queue
import threading
import time
from collections import OrderedDict
from pathlib import Path
from typing import Any, Iterable, Iterator

import jinja2

from . import __version__, cexpr, convert, drawing, edit, newmodule, qmodel, sequences
from .check import check
from .hsm import ParserException, StateMachineException
from .live import SOURCES, Debugger, Serial, Source, moves
from .project import KINDS, TARGETS, Project, ProjectError, generate, identifier, kind, machine, missing, save
from .simulate import SimulationError, Simulator

WEB = Path(__file__).resolve().parent / "web"
TYPES = {".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".mjs": "text/javascript; charset=utf-8",
         ".css": "text/css; charset=utf-8", ".svg": "image/svg+xml", ".png": "image/png", ".ico": "image/x-icon"}
ERRORS = (drawing.DrawingError, ProjectError, SimulationError, StateMachineException, ParserException, qmodel.ModelError, cexpr.CError,
          jinja2.TemplateError, OSError, ValueError)
LINGER = 5.0                                             # seconds that a system stays connected without a page
QUEUE = 100_000                                          # messages that wait for a slow page


class ServiceError(Exception):
    """Something the user can read."""


class Service:
    def __init__(self, roots: Iterable[str | Path] = (".",), opened: str | Path | None = None):
        self.roots = [Path(r).expanduser().resolve() for r in roots]
        self.opened = Path(opened).expanduser().resolve() if opened else None
        self._simulations: OrderedDict[str, Simulator] = OrderedDict()
        self._number = itertools.count(1)
        self._lock = threading.Lock()
        self._listeners: list[queue.Queue] = []
        self.sources: dict[str, type[Source]] = dict(SOURCES)   # a host program adds its own
        self.live: Source | None = None
        self._status: dict[str, Any] = {}

    # files ----------------------------------------------------------------------------------------------
    @staticmethod
    def page(name: str) -> tuple[bytes, str] | None:
        """A file of the page: (content, type)."""
        path = (WEB / (name or "main.html")).resolve()
        if WEB not in path.parents or not path.is_file() or path.suffix not in TYPES:
            return None
        return path.read_bytes(), TYPES[path.suffix]

    def _path(self, text: str) -> Path:
        """A path below one of the folders that were opened up; a relative one belongs to the first."""
        path = Path(text or ".").expanduser()
        path = (path if path.is_absolute() else self.roots[0] / path).resolve()
        if path != self.opened and not any(path == r or r in path.parents for r in self.roots):
            raise ServiceError(f"{path} is outside of the folders of this editor")
        return path

    def call(self, name: str, data: dict[str, Any] | None = None) -> dict[str, Any]:
        do = getattr(self, f"do_{name}", None)
        if do is None:
            raise ServiceError(f"unknown request {name}")
        data = data or {}
        if "model" in data:
            drawing.complete(data["model"])
        try:
            with self._lock:
                return do(**data)
        except ERRORS as error:
            raise ServiceError(str(error)) from error
        except (TypeError, KeyError, AttributeError) as error:
            raise ServiceError(f"{name}: {type(error).__name__}: {error}") from error

    def do_start(self) -> dict:
        return {"version": __version__, "targets": {k: t.title for k, t in TARGETS.items()}, "kinds": KINDS, "roots": [str(r) for r in self.roots],
                "opened": str(self.opened) if self.opened else "", "model": drawing.empty(), "module": newmodule.fields()}

    def do_list(self, path: str = "") -> dict:
        here = self._path(path)
        if not here.is_dir():
            here = here.parent
        folders, files = [], []
        for entry in sorted(here.iterdir(), key=lambda e: e.name.lower()):
            if entry.name.startswith(".") or entry.name in ("node_modules", "__pycache__", "build"):
                continue
            if entry.is_dir():
                folders.append(entry.name)
            elif entry.suffix == ".qmodel" or (entry.suffix == ".html" and _is_drawing(entry)) or (entry.suffix == ".h" and Project(entry).jobs):
                files.append(entry.name)
        up = str(here.parent) if any(r in here.parents for r in self.roots) else ""
        return {"path": str(here), "up": up, "folders": folders, "files": files, "roots": [str(r) for r in self.roots]}

    def do_open(self, path: str) -> dict:
        file, warnings = self._path(path), []
        if file.suffix == ".qmodel":
            model, warnings = convert.from_qmodel(file.read_text(encoding="utf-8"))
            return {"model": model, "name": file.stem, "path": str(file.with_suffix(".html")), "jobs": [], "kind": kind(model), "warnings": warnings, "new": True}
        project = Project(file)
        model = drawing.read(file) if file.suffix == ".html" else project.model()
        return {"model": model, "name": project.name, "path": str(project.drawing), "kind": kind(model, project.jobs),
                "jobs": [j.get("title") or j["output"] for j in project.jobs], "warnings": warnings}

    def do_save(self, path: str, model: dict, svg: str = "", new: bool = False) -> dict:
        file = self._path(path)
        if not file.suffix:
            file = file.with_suffix(".html")
        if file.suffix == ".qmodel":
            file.write_text(convert.to_qmodel(model, file.stem), encoding="utf-8")
            return {"path": str(file), "name": file.stem}
        if file.suffix != ".html":
            raise ServiceError("a drawing is an .html file; .qmodel saves the machine for QP")
        if file.exists() and (new or not _is_drawing(file)):
            raise ServiceError(f"{file.name} is already there" + ("" if _is_drawing(file) else " and is no drawing"))
        drawing.write(file, model, svg)
        return {"path": str(file), "name": file.stem, "jobs": [j.get("title") or j["output"] for j in Project(file).jobs]}

    # the machine -------------------------------------------------------------------------------------------
    def do_edit(self, model: dict, command: dict) -> dict:
        return {"select": edit.apply(model, command), "model": model}

    def do_check(self, model: dict) -> dict:
        return {"problems": [p.as_dict() for p in check(model)]}

    def do_generate(self, model: dict, name: str, target: str = "c") -> dict:
        if target == "qmodel":
            return {"files": {f"{identifier(name)}.qmodel": convert.to_qmodel(model, name)}}
        return {"files": generate(model, name, target)}

    def do_write(self, model: dict, name: str, target: str, folder: str) -> dict:
        files = generate(model, name, target)
        written = save(files, self._path(folder), target, name)
        return {"written": [str(p) for p in written], "missing": missing(model, files, self._path(folder), target, name)}

    def do_run(self, model: dict, path: str) -> dict:
        """The jobs of the project; they read the drawing as the editor has it."""
        return {"written": [str(p) for p in Project(self._path(path)).run(model)]}

    # simulation ----------------------------------------------------------------------------------------------
    def do_simulate(self, model: dict, answers: dict | None = None) -> dict:
        number, simulator = str(next(self._number)), Simulator(model, answers)
        simulator.start()
        self._simulations[number] = simulator
        while len(self._simulations) > 16:
            self._simulations.popitem(last=False)
        return {"id": number, **simulator.view()}

    def do_send(self, id: str, signal: str = "", answers: dict | None = None) -> dict:            # noqa: A002
        simulator = self._simulations.get(id)
        if simulator is None:
            raise ServiceError("this simulation has ended; start it again")
        simulator.answers.update(answers or {})
        if signal:
            simulator.send(signal)
        return {"id": id, **simulator.view()}

    def do_fire(self, id: str, transition: str, answers: dict | None = None) -> dict:               # noqa: A002
        simulator = self._simulations.get(id)
        if simulator is None:
            raise ServiceError("this simulation has ended; start it again")
        simulator.answers.update(answers or {})
        simulator.fire(transition)
        return {"id": id, **simulator.view()}

    # saved test sequences --------------------------------------------------------------------------------------
    def do_record(self, id: str, name: str) -> dict:                                                 # noqa: A002
        simulator = self._simulations.get(id)
        if simulator is None:
            raise ServiceError("this simulation has ended; start it again")
        return {"test": sequences.record(simulator, name)}

    def do_expect(self, model: dict, test: dict) -> dict:
        return {"test": sequences.expect(model, test)}

    def do_test(self, model: dict) -> dict:
        return sequences.run_all(model)

    # a running system --------------------------------------------------------------------------------------------
    def events(self) -> Iterator[list[dict]]:
        """What the running system reports, in lists, while anybody listens; an empty list when there is nothing new.
        Every list begins with the state of the connection and the time of the system."""
        heard: queue.Queue = queue.Queue(QUEUE)
        self._listeners.append(heard)
        try:
            yield [self._condition()]
            while True:
                batch = []
                try:
                    batch.append(heard.get(timeout=0.5))
                    time.sleep(0.04)                      # what comes in quick succession goes together
                    while len(batch) < 5000:
                        batch.append(heard.get_nowait())
                except queue.Empty:
                    pass
                yield [self._condition(), *batch] if batch or self.live else []
        finally:
            self._listeners.remove(heard)
            live = self.live

            def nobody() -> None:                         # the page was closed: give the port back
                if live is self.live and not self._listeners:
                    self.do_live_stop()
            if live:
                later = threading.Timer(LINGER, nobody)
                later.daemon = True
                later.start()

    def _condition(self) -> dict:
        source = self.live
        return {"type": "status", "source": self._status.get("source", ""), **self._status, **({"now": source.clock()} if source else {})}

    def _report(self, message: dict) -> None:
        for heard in list(self._listeners):
            try:
                heard.put_nowait(message)
            except queue.Full:                            # a page that does not keep up
                self._status["lost"] = self._status.get("lost", 0) + 1

    def do_live_start(self, source: str, options: dict | None = None) -> dict:
        self.do_live_stop()
        kind = self.sources.get(source)
        if kind is None:
            raise ServiceError(f"unknown source {source}")
        self._status = status = {"source": source, "connected": False}
        live = kind(self._report, status.update, options or {})
        try:
            live.start()
        except ERRORS:
            live.stop()
            self._status = {}
            raise
        self.live = live
        return {**self._condition(), "options": live.options}

    def do_live_stop(self) -> dict:
        live, self.live, self._status = self.live, None, {}
        if live:
            live.stop()
        return {}

    def do_live_send(self, text: str) -> dict:
        return {"sent": bool(self.live and self.live.send(text))}

    def do_live_feed(self, messages: list[dict], t: float = 0.0, running: bool = True, ended: bool = False) -> dict:
        """What a debugger saw. ``live`` is 0 while no page follows it, and another number when one begins to: then it
        is to tell everything once more. ``send``: the events that the page wants in the program, "@lamp SWITCH"."""
        live = self.live
        if not isinstance(live, Debugger):
            return {"live": 0}
        live.feed(messages, float(t), running, ended)
        wanted, live.wanted = live.wanted, []
        return {"live": live.number, "send": wanted}

    def do_live_map(self, model: dict) -> dict:
        return moves(machine(model))

    def do_live_sources(self) -> dict:
        return {"sources": {k: {"title": s.title, "fields": [{"name": n, "title": t, "value": v, "hint": h} for n, t, v, h in s.fields]} for k, s in self.sources.items()},
                "ports": Serial.found()}

    def do_new_module(self, folder: str, name: str, **values: str) -> dict:
        made = newmodule.create(self._path(folder), name, **values)
        return {"path": str(made), "open": str(made / "doc" / f"{made.name}.html")}

    def close(self) -> None:
        self.do_live_stop()


def _is_drawing(path: Path) -> bool:
    try:
        return "chsm-json-data" in path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return False
