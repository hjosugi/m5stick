"""Loopback-only controller. Loading the page never opens a serial port."""
import argparse
import base64
import configparser
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer

from serial.tools import list_ports
from serial import Serial

if __package__:
    from . import companion, watch
else:
    import companion, watch

HERE = Path(__file__).resolve().parent
PROFILE = HERE.parent / ".local" / "settings.json"
APP = HERE.parent / "build" / "watch-settings.wasm"
PRESETS = ["Build", "Calendar", "Slack", "Discord"]
MUSE_CITIES = ["", "Tokyo"] + [city for city in companion.CITIES if city != "Tokyo"]
CITY_JA = dict(zip(companion.CITIES, (
    "札幌", "仙台", "東京", "横浜", "新潟", "金沢", "名古屋", "京都", "大阪",
    "神戸", "広島", "高松", "福岡", "鹿児島", "那覇"), strict=True))


def checked(data):
    if not isinstance(data, dict) or set(data) != {"city", "apps"}:
        raise ValueError("設定には都市と通知元だけを指定してください")
    city, apps = data["city"], data["apps"]
    if not isinstance(city, str) or city not in MUSE_CITIES:
        raise ValueError("都市を選び直してください")
    if not isinstance(apps, list) or len(apps) > 32 or not all(isinstance(a, str) for a in apps):
        raise ValueError("通知元は 32 個まで選べます")
    return {"city": city, "apps": list(dict.fromkeys(map(companion.app_name, apps)))}


def load():
    if not PROFILE.exists():
        return {"city": "Tokyo", "apps": []}
    return checked(json.loads(PROFILE.read_text(encoding="utf-8")))


def save(data):
    profile = checked(data)
    PROFILE.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w", dir=PROFILE.parent, delete=False, encoding="utf-8") as f:
        json.dump(profile, f, ensure_ascii=False, indent=2)
    os.replace(f.name, PROFILE)
    return profile


def app_candidates():
    names = set(PRESETS + ["Brave", "Firefox", "Thunderbird", "Signal", "Telegram", "Terminal"])
    for folder in (Path("/usr/share/applications"), Path.home() / ".local/share/applications"):
        for file in folder.glob("*.desktop"):
            cfg = configparser.ConfigParser(interpolation=None, strict=False)
            try:
                cfg.read(file, encoding="utf-8")
                entry = cfg["Desktop Entry"]
                if entry.getboolean("X-GNOME-UsesNotifications", fallback=False):
                    names.add(companion.app_name(entry["Name"]))
            except (OSError, KeyError, ValueError, configparser.Error):
                continue
    return PRESETS + sorted(names - set(PRESETS), key=str.casefold)


def devices():
    return {p.device: ("ESP32-S3（機種を確認）" if (p.vid, p.pid) == (0x303A, 0x1001)
                       else watch.ADAPTERS[(p.vid, p.pid)]) for p in list_ports.comports()
            if (p.vid, p.pid) in watch.ADAPTERS}


def muse_settings(lines):
    if isinstance(lines, list):
        for line in reversed(lines):
            if not isinstance(line, str):
                continue
            line = re.sub(r"^[0-9]+\.[0-9]{3} ", "", line)
            if not line.startswith("WCSET "):
                continue
            # A pending or malformed last record invalidates all older exports.
            match = re.fullmatch(r"WCSET ([0-9]{2}) ([01]{4})", line)
            if not match or int(match[1]) >= len(MUSE_CITIES):
                break
            apps = [a for a, bit in zip(PRESETS, match[2]) if bit == "1"]
            return {"city": MUSE_CITIES[int(match[1])], "apps": apps}
    raise ValueError("Watch Settings の Send to PC で A を押すか、左をタップしてください")


def muse_query(port, command, *, transfer=False):
    port.write(b"\n>" + command + b"\n")
    until = time.monotonic() + 4
    while time.monotonic() < until:
        line = port.read_until(b"\n", 8192)
        if not line.startswith(b"@app "):
            continue
        result = json.loads(line[5:])
        if isinstance(result, dict) and result.get("ok") is True:
            if transfer:
                return result
            if isinstance(result.get("payload"), dict):
                return result["payload"]
        break
    raise ValueError("Muse の Run apps と接続先を確認してください")


def launch_muse(port):
    # Same temporary upload as SDK app.py. No path or code from HTTP clients.
    if not APP.is_file():
        raise ValueError("先に make muse-settings-test で Watch Settings をビルドしてください")
    data = APP.read_bytes()
    if not data.startswith(b"\0asm") or b'"name":"watch-settings"' not in data or len(data) > 16384:
        raise ValueError("Watch Settings を再ビルドしてください")
    if muse_query(port, b"app.begin", transfer=True).get("bytes") != 0:
        raise ValueError("Muse が転送を開始できませんでした")
    # 576 bytes become 768 base64 characters, below the console line limit.
    for offset in range(0, len(data), 576):
        piece = data[offset:offset + 576]
        encoded = base64.b64encode(piece)
        if offset + len(piece) < len(data):
            result = muse_query(port, b"app+=" + encoded, transfer=True)
            if result.get("bytes") != offset + len(piece):
                raise ValueError("USB 転送が途中で切れました")
        else:
            result = muse_query(port, b"app=" + encoded)
            if result.get("app") != "watch-settings":
                raise ValueError("Watch Settings の起動を確認できませんでした")


def read_muse(device, *, launch=False):
    port = Serial(baudrate=115200, timeout=1, write_timeout=1, exclusive=True)
    port.port = device
    port.dtr = port.rts = False
    with port:
        status = muse_query(port, b"app.status")
        if launch:
            if status.get("state") != "idle":
                raise ValueError("実行中の Muse アプリやメニューを閉じてください")
            launch_muse(port)
            return {"running": True}
        if status.get("state") != "running" or status.get("app") != "watch-settings":
            raise ValueError("別の Muse 端末で Watch Settings を開いてください")
        return muse_settings(muse_query(port, b"app.logs").get("lines"))


class Controller:
    child = None
    device = None
    state = "停止中"

    def status(self):
        if self.child and self.child.poll() is not None:
            self.child = self.device = None
            self.state = "接続終了。WristClock の起動とポートを確認してください"
        return {"active": self.child is not None, "device": self.device, "message": self.state}

    def stop(self):
        if self.child:
            self.child.terminate()
            try:
                self.child.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.child.kill()
                self.child.wait()
        self.child = self.device = None
        self.state = "停止中"

    def action(self, op, data):
        status = self.status()
        if op == "init":
            return dict(status, profile=load(), ports=devices(), choices=app_candidates(), cities=CITY_JA)
        if op == "status":
            return status
        if op == "save":
            return {"profile": save(data)}
        if op == "stop":
            self.stop()
            return self.status()
        if op == "ports":
            return {"ports": devices()}
        device = data.get("device")
        if not isinstance(device, str) or device not in devices():
            raise ValueError("接続先を選び直してください")
        if op in ("muse", "launch"):
            if device == self.device:
                raise ValueError("時計とは別の Muse 端末を選んでください")
            if op == "launch":
                return read_muse(device, launch=True)
            return {"profile": read_muse(device)}
        if op != "start" or status["active"]:
            raise ValueError("連携を停止してから開始してください")
        profile = checked(data.get("profile"))
        args = [sys.executable, "-B", "-u", str(HERE / "watch.py"), "--port", device, "link"]
        if profile["city"]:
            args.extend(["--city", profile["city"]])
        for name in profile["apps"]:
            args.append("--app=" + name)
        if not profile["apps"] and not profile["city"]:
            raise ValueError("天気か通知元を選んでください")
        self.child = subprocess.Popen(args, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                      stderr=subprocess.STDOUT, text=True)
        self.device = device
        self.state = "接続を確認中"
        # Only report a successful link after the board handshake and bus setup.
        import threading
        threading.Thread(target=self.progress, args=(self.child,), daemon=True).start()
        return self.status()

    def progress(self, child):
        with child.stdout:
            for line in child.stdout:
                if child is not self.child:
                    return
                if line.startswith("USB 連携中"):
                    self.state = "連携中"
                elif "Open-Meteo" in line or line.startswith("天気を取得できません"):
                    self.state = line.strip()


class Page(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def respond(self, content, mime, code=200):
        self.send_response(code)
        self.send_header("Content-Type", mime + "; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy", "default-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'")
        self.send_header("Content-Length", str(len(content)))
        self.end_headers()
        self.wfile.write(content)

    def do_GET(self):
        if self.headers.get("Host") != self.server.host:
            return self.send_error(403)
        routes = {"/": ("index.html", "text/html"), "/style.css": ("style.css", "text/css"),
                  "/app.js": ("app.js", "text/javascript")}
        if self.path not in routes:
            return self.send_error(404)
        name, mime = routes[self.path]
        self.respond((HERE / "settings_ui" / name).read_bytes(), mime)

    def do_POST(self):
        if (self.headers.get("Host") != self.server.host or
                self.headers.get("Origin") != "http://" + self.server.host or
                self.headers.get("Content-Type") != "application/json" or
                not self.path.startswith("/api/")):
            return self.send_error(403)
        code = 200
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if not 0 < length <= 8192:
                raise ValueError("設定が大きすぎます")
            data = json.loads(self.rfile.read(length))
            if not isinstance(data, dict):
                raise ValueError("設定形式を確認してください")
            result = self.server.controller.action(self.path[5:], data)
        except OSError:
            result, code = {"error": "ファイルか USB にアクセスできません。接続と使用状況を確認してください"}, 400
        except ValueError as error:
            result, code = {"error": str(error)}, 400
        self.respond(json.dumps(result).encode(), "application/json", code)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--no-open", action="store_true")
    parser.add_argument("--port", type=int, default=0)
    args = parser.parse_args()
    with HTTPServer(("127.0.0.1", args.port), Page) as server:
        server.controller = Controller()
        server.host = f"127.0.0.1:{server.server_port}"
        url = "http://" + server.host + "/"
        print(url, flush=True)
        if not args.no_open:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            server.controller.stop()


if __name__ == "__main__":
    main()
