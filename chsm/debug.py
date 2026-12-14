"""The debug channel: a running machine connects over TCP and reports, one JSON object per line.

    {"type": "state",     "active": ["s_idle"]}
    {"type": "variables", "vars": {"counter": 5}}
    {"type": "event",     "name": "TICK", "data": "optional"}
    {"type": "reset"}
"""
from __future__ import annotations

import json
import socket
import threading
from typing import Any, Callable

PORT = 9999


class DebugServer:
    def __init__(self, emit: Callable[[str, dict], None]):
        self.emit = emit                                  # ("DEBUG_STATUS" | "DEBUG_UPDATE", data)
        self.port = 0
        self._listener: socket.socket | None = None
        self._client: socket.socket | None = None

    @property
    def running(self) -> bool:
        return self._listener is not None

    def start(self, port: int = PORT) -> int:
        self.stop()
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            listener.bind(("127.0.0.1", port))
        except OSError:
            listener.close()
            raise
        listener.listen(1)
        self._listener, self.port = listener, listener.getsockname()[1]
        threading.Thread(target=self._serve, args=(listener,), daemon=True, name="chsm debug channel").start()
        self.emit("DEBUG_STATUS", {"listening": True, "connected": False, "port": self.port})
        return self.port

    def stop(self) -> None:
        listener, self._listener = self._listener, None
        for part in (self._client, listener):
            if part is not None:
                try:
                    part.shutdown(socket.SHUT_RDWR)       # wakes the thread that waits in it
                except OSError:
                    pass
                part.close()
        self._client = None
        if listener:
            self.emit("DEBUG_STATUS", {"listening": False, "connected": False})

    def _serve(self, listener: socket.socket) -> None:
        while self._listener is listener:
            try:
                client, _ = listener.accept()
            except OSError:
                return
            self._client = client
            self.emit("DEBUG_STATUS", {"listening": True, "connected": True, "port": self.port})
            try:
                with client.makefile("r", encoding="utf-8", errors="replace") as lines:
                    for line in lines:
                        try:
                            message = json.loads(line)
                        except json.JSONDecodeError:
                            continue
                        if isinstance(message, dict):
                            self.emit("DEBUG_UPDATE", message)
            except OSError:
                pass
            self._client = None
            if self._listener is listener:
                self.emit("DEBUG_STATUS", {"listening": True, "connected": False, "port": self.port})
                self.emit("DEBUG_UPDATE", {"type": "reset"})

    def send(self, message: Any) -> bool:
        """To the machine, for instance {"type": "signal", "name": "TICK"}."""
        client = self._client
        if client is None:
            return False
        try:
            client.sendall((json.dumps(message) + "\n").encode("utf-8"))
        except OSError:
            return False
        return True
