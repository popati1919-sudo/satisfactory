"""Local read-only dashboard. No third-party dependencies."""
import argparse
import base64
import hmac
import json
import secrets
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

def snapshot(path, demo=False):
    if demo:
        return {"mode":"demo","difficulty":"hard","next_event_seconds":420,"active_incidents":1,"experimental_effects":False,"machines":[{"id":"Constructeur 01","type":"Constructeur","wear":76,"incident":"Surchauffe","remaining_seconds":90,"effect_applied":False},{"id":"Assembleur 02","type":"Assembleur","wear":24,"incident":"","remaining_seconds":0,"effect_applied":False}],"history":["Surchauffe — Constructeur 01"]}
    try:
        if time.time()-path.stat().st_mtime>20:
            return {"mode":"offline","error":"Données anciennes : jeu arrêté ou export interrompu."}
        data=json.loads(path.read_text(encoding="utf-8-sig"))
        if not isinstance(data,dict) or not isinstance(data.get("machines"),list):
            raise ValueError("invalid snapshot")
        return data
    except (OSError,ValueError):
        return {"mode":"offline","error":"En attente du jeu."}

def handler(path,demo,password):
    expected="Basic "+base64.b64encode(("admin:"+password).encode()).decode()
    page=Path(__file__).with_name("index.html").read_bytes()
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            auth=self.headers.get("Authorization","")
            if not hmac.compare_digest(auth.encode(),expected.encode()):
                self.send_response(401)
                self.send_header("WWW-Authenticate",'Basic realm="Factory Crisis"')
                self.send_header("Cache-Control","no-store")
                self.end_headers()
                return
            route=urlsplit(self.path).path.rstrip("/") or "/"
            if route=="/favicon.ico":
                self.send_response(204)
                self.end_headers()
                return
            if route in ("/", "/index.html", "/dashboard", "/dashboard/index.html"):
                body,kind=page,"text/html; charset=utf-8"
            elif route=="/api/status":
                body,kind=json.dumps(snapshot(path,demo),ensure_ascii=False).encode(),"application/json; charset=utf-8"
            else:
                self.send_error(404)
                return
            self.send_response(200)
            self.send_header("Content-Type",kind)
            self.send_header("Content-Length",str(len(body)))
            self.send_header("Cache-Control","no-store")
            self.send_header("X-Content-Type-Options","nosniff")
            self.send_header("X-Frame-Options","DENY")
            self.send_header("Content-Security-Policy","default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'")
            self.end_headers()
            self.wfile.write(body)
    return Handler

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--snapshot",type=Path,default=Path("status.json"))
    p.add_argument("--demo",action="store_true")
    p.add_argument("--port",type=int,default=8765)
    args=p.parse_args()
    password=secrets.token_urlsafe(24)
    with ThreadingHTTPServer(("127.0.0.1",args.port),handler(args.snapshot,args.demo,password)) as server:
        print(f"http://127.0.0.1:{args.port} | admin | {password}",flush=True)
        server.serve_forever()
if __name__=="__main__":
    main()
