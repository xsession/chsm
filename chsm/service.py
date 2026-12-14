"""What the editor page asks for, as one call: ``Service.call(name, data) -> dict``. No web server in here: chsm/server.py
serves it alone, and a host program (the Lab of embeddyn) can serve it under an address of its own.
"""
from __future__ import annotations

import itertools
import queue
import threading
from collections import OrderedDict
from pathlib import Path
from typing import Any, Iterable

import jinja2

from . import __version__, cexpr, convert, drawing, edit, newmodule, qmodel
from .check import check
from .debug import PORT, DebugServer
from .hsm import ParserException, StateMachineException
from .project import TARGETS, Project, ProjectError, generate, identifier, save
from .simulate import SimulationError, Simulator

WEB = Path(__file__).resolve().parent / "web"
TYPES = {".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".mjs": "text/javascript; charset=utf-8",
         ".css": "text/css; charset=utf-8", ".svg": "image/svg+xml", ".png": "image/png", ".ico": "image/x-icon"}
ERRORS = (drawing.DrawingError, ProjectError, SimulationError, StateMachineException, ParserException, qmodel.ModelError, cexpr.CError,
          jinja2.TemplateError, OSError, ValueError)
SUFFIXES = (".html", ".qmodel", ".h")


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
        self.debug = DebugServer(self._emit)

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
        return {"version": __version__, "targets": {k: t.title for k, t in TARGETS.items()}, "roots": [str(r) for r in self.roots],
                "opened": str(self.opened) if self.opened else "", "model": drawing.empty(), "debug_port": PORT, "module": newmodule.fields()}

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
            return {"model": model, "name": file.stem, "path": str(file.with_suffix(".html")), "jobs": [], "warnings": warnings, "new": True}
        project = Project(file)
        return {"model": drawing.read(file) if file.suffix == ".html" else project.model(), "name": project.name, "path": str(project.drawing),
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
        written = save(generate(model, name, target), self._path(folder), target, name)
        return {"written": [str(p) for p in written]}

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

    # debug channel -------------------------------------------------------------------------------------------
    def _emit(self, event: str, data: dict) -> None:
        for listener in list(self._listeners):
            listener.put({"event": event, "data": data})

    def listen(self) -> queue.Queue:
        """A queue that gets what the debug channel reports; give it back to ``leave``."""
        listener: queue.Queue = queue.Queue()
        self._listeners.append(listener)
        return listener

    def leave(self, listener: queue.Queue) -> None:
        if listener in self._listeners:
            self._listeners.remove(listener)

    def do_debug_start(self, port: int = PORT) -> dict:
        return {"port": self.debug.start(int(port))}

    def do_debug_stop(self) -> dict:
        self.debug.stop()
        return {}

    def do_debug_send(self, message: dict) -> dict:
        return {"sent": self.debug.send(message)}

    def do_new_module(self, folder: str, name: str, **values: str) -> dict:
        made = newmodule.create(self._path(folder), name, **values)
        return {"path": str(made), "open": str(made / "doc" / f"{made.name}.html")}

    def close(self) -> None:
        self.debug.stop()


def _is_drawing(path: Path) -> bool:
    try:
        return "chsm-json-data" in path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return False
