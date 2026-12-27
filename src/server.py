#!/usr/bin/env python3
"""Local HTTP + God Mode command server for E.V.O.L.V.E (127.0.0.1 only)."""
import http.server
import os
import sys

class Handler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass

    def do_POST(self):
        if self.path == "/cmd":
            n = int(self.headers.get("Content-Length", "0"))
            body = self.rfile.read(n).decode("utf-8", "ignore").strip()
            if body:
                with open("cmd.tmp", "a") as f:
                    f.write(body + "\n")
                os.replace("cmd.tmp", "cmd.txt")
            self.send_response(200)
            self.end_headers()
            self.wfile.write(b"ok")
        else:
            self.send_response(404)
            self.end_headers()

if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8738
    http.server.ThreadingHTTPServer(("127.0.0.1", port), Handler).serve_forever()
