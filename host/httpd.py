"""Only named assets are public. The project folder is never a web root."""
from http import HTTPStatus
from pathlib import Path

from websockets.datastructures import Headers
from websockets.http11 import Response

ROOT = Path(__file__).resolve().parents[1] / "receiver"
PUBLIC = {"/": "speaker.html", "/site.css": "site.css", "/app.js": "app.js",
          "/engine.js": "engine.js", "/mark.svg": "mark.svg"}
DESK = {"/desk": "desk.html", "/studio.js": "studio.js", "/capture.js": "capture.js",
        "/measure.js": "measure.js", "/guide": "guide.html"}
MIME = {".html": "text/html", ".js": "text/javascript", ".css": "text/css",
        ".svg": "image/svg+xml"}


def assets(authority, tls, local):
    expected_origin = ("https://" if tls else "http://") + authority
    sources = {**PUBLIC, **(DESK if local else {})}
    cached = {k: (MIME[Path(v).suffix], (ROOT / v).read_bytes()) for k, v in sources.items()}

    def process(conn, req):
        if req.headers.get_all("Host") != [authority]:
            return conn.respond(HTTPStatus.FORBIDDEN, "Invalid host")
        if req.path == "/socket":
            if (req.headers.get_all("Origin") != [expected_origin]
                    or req.headers.get_all("Upgrade") not in (["websocket"], ["WebSocket"])):
                return conn.respond(HTTPStatus.FORBIDDEN, "Invalid origin")
            return None
        if req.path not in cached:
            return conn.respond(HTTPStatus.NOT_FOUND, "No such page")
        mime, data = cached[req.path]
        ws = ("wss" if tls else "ws") + "://" + authority
        policy = ("default-src 'self'; script-src 'self'; style-src 'self'; "
                  "img-src 'self'; media-src 'self' blob:; connect-src 'self' " + ws +
                  "; frame-ancestors 'none'; object-src 'none'; base-uri 'none'; form-action 'none'")
        headers = Headers({
            "Content-Type": mime + "; charset=utf-8", "Content-Length": str(len(data)),
            "Cache-Control": "no-store", "Referrer-Policy": "no-referrer",
            "Content-Security-Policy": policy, "X-Content-Type-Options": "nosniff",
            "Permissions-Policy": "camera=()" + ("" if local else ", microphone=(), display-capture=()"),
            "Connection": "close",
        })
        return Response(200, "OK", headers, data)
    return process
