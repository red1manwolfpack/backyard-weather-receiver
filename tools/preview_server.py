# Test server: serves web/index.html and forwards /data.json to the receiver
import http.server, urllib.request, os, sys
BOARD = os.environ.get("BOARD", "http://weather.local")  # your receiver's address
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "web")
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        path = self.path.split("?")[0]
        if path in ("/", "/index.html"):
            body = open(os.path.join(ROOT, "index.html"), "rb").read(); ct = "text/html"
        else:
            try:
                r = urllib.request.urlopen(BOARD + self.path, timeout=5); body = r.read(); ct = r.headers.get("Content-Type", "application/json")
            except Exception as e:
                self.send_response(502); self.end_headers(); return
        self.send_response(200); self.send_header("Content-Type", ct); self.send_header("Cache-Control", "no-store"); self.end_headers(); self.wfile.write(body)
    def log_message(self, *a): pass
http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1]) if len(sys.argv) > 1 else 8765), H).serve_forever()
