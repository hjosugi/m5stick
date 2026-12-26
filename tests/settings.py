"""Local, synthetic profiles and USB exchanges. No desktop or serial access."""
import base64
from concurrent.futures import ThreadPoolExecutor
import json
import os
import select
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import settings


class SettingsTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.file = Path(folder.name) / "settings.json"
        self.enterContext(patch.object(settings, "PROFILE", self.file))
        self.controller = settings.Controller()

    def test_profile_without_device(self):
        with patch.object(settings, "Serial", side_effect=AssertionError):
            self.assertEqual(settings.load(), {"city": "Tokyo", "apps": []})
            self.assertFalse(self.file.exists())
            self.controller.action("save", {"city": "", "apps": ["例", "Build", "例"]})
            self.assertEqual(settings.load(), {"city": "", "apps": ["例", "Build"]})
            self.assertEqual(self.file.stat().st_mode & 0o777, 0o600)
            for data in [None, {}, {"city": "Unknown", "apps": []},
                         {"city": "Tokyo", "device": "serial", "apps": []},
                         {"city": "Tokyo", "apps": ["x"] * 33},
                         {"city": "Tokyo", "apps": ["a\nb"]}]:
                with self.assertRaises(ValueError):
                    settings.save(data)
            self.assertEqual(settings.load()["apps"], ["例", "Build"])

    def test_muse_protocol(self):
        valid = "0.001 WCSET 01 1100"
        self.assertEqual(settings.muse_settings(["WCSET pending", valid, "other"]),
                         {"city": "Tokyo", "apps": ["Build", "Calendar"]})
        self.assertEqual(settings.muse_settings(["WCSET 00 0000"]), {"city": "", "apps": []})
        for invalid in ["pending", "16 1100", "01 0012", "01 100", "01 1111 text"]:
            with self.assertRaises(ValueError):
                settings.muse_settings([valid, "1.234 WCSET " + invalid])
        with self.assertRaises(ValueError):
            settings.muse_settings(["other WCSET 01 1100"])

    def test_muse_order(self):
        source = (Path(__file__).resolve().parents[1] / "examples/watch-settings.c").read_text()
        def labels(name):
            values = source.split(f"{name}[] = {{", 1)[1].split("};", 1)[0]
            return re.findall(r'"([^"]+)"', values)
        self.assertEqual(labels("cities"), ["Off"] + settings.MUSE_CITIES[1:])
        self.assertEqual(labels("fields")[1:-1], settings.PRESETS)
        for i, city in enumerate(settings.MUSE_CITIES):
            self.assertEqual(settings.muse_settings([f"WCSET {i:02d} 0011"]),
                             {"city": city, "apps": ["Slack", "Discord"]})

    def test_console_lines_on_virtual_port(self):
        master, slave = os.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        replies = [(b"app.status", {"state": "running", "app": "watch-settings"}),
                   (b"app.logs", {"lines": ["0.001 WCSET pending", "1.002 WCSET 01 1100"]})]
        with ThreadPoolExecutor(max_workers=1) as pool:
            future = pool.submit(settings.read_muse, os.ttyname(slave))
            for query, payload in replies:
                expected = b"\n>" + query + b"\n"
                received = bytearray()
                while len(received) < len(expected):
                    self.assertTrue(select.select([master], [], [], 6)[0])
                    received.extend(os.read(master, 1024))
                self.assertEqual(received, expected)
                result = json.dumps({"ok": True, "payload": payload}).encode()
                os.write(master, b"@app " + result + b"\r\n")
            self.assertEqual(future.result(), {"city": "Tokyo", "apps": ["Build", "Calendar"]})

    @patch.object(settings, "Serial")
    def test_launch_only_when_idle(self, serial):
        port = serial.return_value
        data = b'\x00asm"name":"watch-settings"' + bytes(600)
        app = self.file.parent / "app.wasm"
        app.write_bytes(data)
        self.enterContext(patch.object(settings, "APP", app))
        idle = b'@app {"ok":true,"payload":{"state":"idle"}}'
        start = b'@app {"ok":true,"bytes":0}'
        for replies in [[b'@app {"ok":true,"payload":{"state":"running"}}'],
                        [idle, start, b'@app {"ok":true,"bytes":0}']]:
            port.read_until.side_effect = replies
            with self.assertRaises(ValueError):
                settings.read_muse("muse", launch=True)
            self.assertEqual(port.write.call_count, len(replies))
            port.reset_mock()
        port.read_until.side_effect = [idle, start, b'@app {"ok":true,"bytes":576}',
                                       b'@app {"ok":true,"payload":{"app":"watch-settings"}}']
        self.assertEqual(settings.read_muse("muse", launch=True), {"running": True})
        self.assertEqual([item.args[0] for item in port.write.call_args_list], [
            b"\n>app.status\n", b"\n>app.begin\n",
            b"\n>app+=" + base64.b64encode(data[:576]) + b"\n",
            b"\n>app=" + base64.b64encode(data[576:]) + b"\n"])

    @patch.object(settings, "devices", return_value={"watch": "Plus2", "muse": "ESP32-S3"})
    @patch.object(settings, "Serial")
    def test_read_only_current_app(self, serial, _devices):
        def reply(**payload):
            return b"@app " + json.dumps({"ok": True, "payload": payload}).encode() + b"\n"
        port = serial.return_value
        self.controller.device = "watch"
        for device in ["watch", "/dev/other"]:
            with self.assertRaises(ValueError):
                self.controller.action("muse", {"device": device})
        serial.assert_not_called()
        port.read_until.side_effect = [reply(state="running", app="jst-clock")]
        with self.assertRaises(ValueError):
            self.controller.action("muse", {"device": "muse"})
        port.write.assert_called_once_with(b"\n>app.status\n")
        port.read_until.side_effect = [
            b"boot\n", reply(state="running", app="watch-settings"),
            reply(lines=["0.010 WCSET pending", "1.002 WCSET 09 1000"])]
        result = self.controller.action("muse", {"device": "muse"})
        self.assertEqual(result["profile"], {"city": "Osaka", "apps": ["Build"]})
        port.write.assert_called_with(b"\n>app.logs\n")
        self.assertFalse(self.file.exists())


if __name__ == "__main__":
    unittest.main()
