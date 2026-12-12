import json
import os
import socket
import traceback
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler

KV_HOST = "127.0.0.1"
KV_PORT = 6380
WEB_PORT = 8080
WEB_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "web")


def send_to_kv(command):
    try:
        with socket.create_connection((KV_HOST, KV_PORT), timeout=3) as s:
            s.sendall((command + "\n").encode())
            data = b""
            while not data.endswith(b"\n"):
                chunk = s.recv(1024)
                if not chunk:
                    break
                data += chunk
            return data.decode(errors="replace").rstrip("\n") or "(no reply)"
    except OSError as e:
        return f"ERR cannot reach kv_store: {e}"


class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=WEB_DIR, **kwargs)

    def do_POST(self):
        if self.path != "/api/command":
            self.send_error(404)
            return
        try:
            length = int(self.headers.get("Content-Length", 0))
            body = json.loads(self.rfile.read(length) or b"{}")
            command = str(body.get("command", "")).strip()
            if not command or "\n" in command or "\r" in command:
                return self._json({"reply": "ERR send one line at a time"}, 400)
            self._json({"reply": send_to_kv(command)})
        except Exception:
            traceback.print_exc()
            self._json({"reply": "ERR website server error, see its terminal"}, 500)

    def _json(self, data, status=200):
        payload = json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)


if __name__ == "__main__":
    server = ThreadingHTTPServer(("127.0.0.1", WEB_PORT), Handler)
    print(f"Website at http://127.0.0.1:{WEB_PORT}")
    server.serve_forever()
