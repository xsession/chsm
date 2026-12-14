"""The editor on its own: a web server on this computer."""
from __future__ import annotations

import json
import queue
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import unquote, urlsplit

from .service import Service, ServiceError

LIMIT = 64 << 20


def make(service: Service, port: int = 0) -> ThreadingHTTPServer:
    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def _own(self) -> bool:
            """Only pages of this server may ask: no other name for this computer, no other page."""
            here = {f"{name}:{self.server.server_port}" for name in ("127.0.0.1", "localhost")}
            origin = self.headers.get("Origin")
            if self.headers.get("Host") in here and (origin is None or urlsplit(origin).netloc in here):
                return True
            self._send(403, b"only for the editor's own page", "text/plain")
            return False

        def _send(self, status: int, body: bytes, kind: str) -> None:
            self.send_response(status)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self) -> None:
            if not self._own():
                return
            name = unquote(urlsplit(self.path).path).lstrip("/")
            if name == "api/events":
                return self._events()
            found = service.page(name)
            self._send(*((200, *found) if found else (404, b"not found", "text/plain")))

        def do_POST(self) -> None:
            if not self._own():
                return
            size = int(self.headers.get("Content-Length") or 0)
            if size > LIMIT or self.headers.get_content_type() != "application/json":
                self.close_connection = True
                return self._send(400, b"JSON only", "text/plain")
            name = urlsplit(self.path).path.removeprefix("/api/")
            try:
                answer, status = service.call(name, json.loads(self.rfile.read(size) or b"{}")), 200
            except (ServiceError, json.JSONDecodeError) as error:
                answer, status = {"error": str(error)}, 400
            self._send(status, json.dumps(answer).encode(), "application/json")

        def _events(self) -> None:
            self.close_connection = True
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            listener = service.listen()
            try:
                while True:
                    try:
                        self.wfile.write(f"data: {json.dumps(listener.get(timeout=15))}\n\n".encode())
                    except queue.Empty:
                        self.wfile.write(b": still here\n\n")
                    self.wfile.flush()
            except OSError:
                pass
            finally:
                service.leave(listener)

        def log_message(self, *_args) -> None:
            pass

    server = ThreadingHTTPServer(("127.0.0.1", port), Handler)
    server.daemon_threads = True
    return server
