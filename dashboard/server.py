"""Local authenticated dashboard. No third-party dependencies."""
import argparse
import base64
import hmac
import json
import secrets
import time
import os
import threading
import uuid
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

def queue_command(path, data, action, target):
    if data.get("mode")!="live" or not data.get("controls") or not data.get("session"):
        raise ValueError("Commandes désactivées ou jeu hors ligne")
    if action not in ("event","repair","pause","resume"):
        raise ValueError("Commande inconnue")
    if action in ("pause","resume") and not data.get("experimental_effects"):
        raise ValueError("Effets réels désactivés")
    if action!="event" and target not in {m.get("key") for m in data["machines"]}:
        raise ValueError("Machine inconnue")
    dest=path.with_name("command.json")
    if dest.exists():
        try:
            if time.time()-dest.stat().st_mtime<60:
                raise ValueError("Une commande est déjà en attente")
        except FileNotFoundError:
            pass
    ident=uuid.uuid4().hex
    temp=path.with_name("command-"+ident+".tmp")
    try:
        temp.write_text(json.dumps({"id":ident,"session":data["session"],"action":action,"target":target,"expires":int(time.time())+30}),encoding="utf-8")
        os.replace(temp,dest)
    finally:
        temp.unlink(missing_ok=True)
    return ident

def handler(path,demo,password):
    expected="Basic "+base64.b64encode(("admin:"+password).encode()).decode()
    page=Path(__file__).with_name("index.html").read_bytes()
    csrf=secrets.token_urlsafe(32)
    lock=threading.Lock()
    class Handler(BaseHTTPRequestHandler):
        def do_POST(self):
            if not hmac.compare_digest(self.headers.get("Authorization","").encode(),expected.encode()):
                self.send_error(401); return
            if not hmac.compare_digest(self.headers.get("X-FC-Token","").encode(),csrf.encode()):
                self.send_error(403); return
            if self.path!="/api/command" or self.headers.get("Content-Type")!="application/json":
                self.send_error(400); return
            try:
                n=int(self.headers.get("Content-Length","0"))
                if not 0<n<=4096: raise ValueError("Taille invalide")
                body=json.loads(self.rfile.read(n))
                if not isinstance(body,dict) or not isinstance(body.get("action"),str) or not isinstance(body.get("target",""),str): raise ValueError("Format invalide")
                with lock:
                    ident=queue_command(path,snapshot(path,demo),body["action"],body.get("target",""))
                result={"id":ident,"message":"En attente du jeu"}; code=202
            except (ValueError,OSError) as e:
                result={"message":str(e)}; code=400
            raw=json.dumps(result).encode(); self.send_response(code); self.send_header("Content-Type","application/json"); self.send_header("Content-Length",str(len(raw))); self.send_header("Cache-Control","no-store"); self.end_headers(); self.wfile.write(raw)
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
                data=snapshot(path,demo); data["csrf"]=csrf
                body,kind=json.dumps(data,ensure_ascii=False).encode(),"application/json; charset=utf-8"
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
