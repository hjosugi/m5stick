"""Test USB without hardware. The encoder is the same C++ as the sketch."""
import asyncio
import io
import math
import os
import select
import stat
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import wave
from array import array
from contextlib import ExitStack, redirect_stdout
from datetime import datetime
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import companion, watch


class Port(io.BytesIO):
    def __init__(self, response):
        super().__init__(response)
        self.commands = []

    def write(self, buf):
        self.commands.append(buf)


def encode(pcm):
    return subprocess.check_output(["build/encode"], input=pcm.tobytes())


class TestUsb(unittest.TestCase):
    def test_display_line(self):
        self.assertEqual(companion.display_line("  ビルド完了\nOK "), "ビルド完了 OK")
        self.assertEqual(companion.display_line("通知" * 7), "通知" * 4 + "通")
        self.assertEqual(companion.display_line("📩"), "?")
        self.assertEqual(companion.note("Mail", "新着"), "NOTE 4d61696c e696b0e79d80")
        with self.assertRaises(ValueError):
            companion.note("PC", "  ")
        for bad in ("", "a',arg1='bad", "a\n", "*"):
            with self.assertRaises(ValueError):
                companion.app_name(bad)
        for bad in (b"WC INBOX 5", b"WC INBOX", b"WC ERROR"):
            with self.assertRaises(ValueError):
                companion.inbox_reply(bad)

    def test_number(self):
        with patch("sys.stdin.isatty", return_value=False):
            with self.assertRaises(ValueError):
                watch.temporary_number()
        with patch("sys.stdin.isatty", return_value=True):
            with patch("getpass.getpass", return_value="001234"):
                port = Port(b"WC INBOX 0\nWC INBOX 1\n")
                with redirect_stdout(io.StringIO()) as out:
                    watch.companion_command(port, SimpleNamespace(action="code"))
                self.assertNotIn("001234", out.getvalue())
                self.assertEqual(port.commands, [b"WC INBOX\n", b"WC CODE 001234\n"])
            for bad in ("123", "12345a", "012345678", "１２３４", "0123\n"):
                with patch("getpass.getpass", return_value=bad):
                    with self.assertRaises(ValueError):
                        watch.temporary_number()

    def test_weather(self):
        current = dict(time=100, temperature_2m=-0.1, relative_humidity_2m=97, weather_code=75)
        units = dict(temperature_2m="°C", relative_humidity_2m="%", time="unixtime")
        data = dict(current=current, current_units=units)
        packet, info = companion.weather_packet("Tokyo", data, 200)
        self.assertEqual(packet, "WX Tokyo -1 97 4 100")
        self.assertIn("雪", info)
        for patch_data in (dict(time=201), dict(time=-3400), dict(temperature_2m=None),
                           dict(temperature_2m=float("nan")), dict(weather_code=100),
                           dict(relative_humidity_2m=101)):
            with self.assertRaises(ValueError):
                companion.weather_packet("Tokyo", dict(data, current={**current, **patch_data}), 200)
        with self.assertRaises(ValueError):
            companion.weather_packet("Tokyo", {}, 100)

    def test_weather_without_notifications(self):
        packet = "WX Tokyo 85 64 2 200"
        args = SimpleNamespace(action="weather", app=[], city="Tokyo")
        port = Port(b"WC WX OK\n")
        with patch.object(companion, "weather", return_value=(packet, "Tokyo")), redirect_stdout(io.StringIO()):
            watch.companion_command(port, args)
            self.assertEqual(port.commands, [f"WC {packet}\n".encode()])
            args.action = "link"
            port = Port(b"WC WX OK\nWC STATUS StickCPlus RTC 45296 81\nWC ERROR\n")
            # Two idle intervals. Verify that a disconnect still stops weather updates.
            with patch.object(asyncio, "to_thread", return_value=(packet, "Tokyo")), \
                    patch.object(asyncio.Queue, "get", side_effect=asyncio.TimeoutError), \
                    self.assertRaisesRegex(ValueError, "時計の状態"):
                watch.companion_command(port, args)
            self.assertEqual(port.commands, [f"WC {packet}\n".encode(), b"WC STATUS\n", b"WC STATUS\n"])
            args.app = ["Mail"]
            port = Port(b"WC ERROR\n")
            with self.assertRaisesRegex(ValueError, "通知"):
                watch.companion_command(port, args)
            self.assertEqual(port.commands, [b"WC INBOX\n"])

    def test_ambiguous_ports(self):
        ports = [SimpleNamespace(device=f"port{i}", vid=0x303a, pid=0x1001) for i in range(2)]
        ports.append(SimpleNamespace(device="other", vid=None, pid=None))
        self.assertEqual(list(watch.candidates(ports)), [
            "port0  303a:1001  候補 StickS3", "port1  303a:1001  候補 StickS3",
        ])

    def test_status(self):
        port = Port(b"WC STATUS StickCPlus RTC 86399 100\r\n")
        self.assertEqual(watch.identify(port), "StickCPlus  RTC 23:59:59  電池 100%")
        self.assertEqual(port.commands, [b"WC STATUS\n"])
        self.assertIn("未設定", watch.identify(Port(b"WC STATUS StickS3 RAM -1 -1\n")))

    def test_sync(self):
        now = datetime(2026, 12, 31, 23, 59, 59)
        port = Port(b"WC TIME RTC 0\n")
        self.assertIn("RTC", watch.sync(port, now))
        self.assertEqual(port.commands, [b"WC TIME 235959\n"])
        for reply in [b"WC ERROR\n", b"WC TIME RTC 86400\n", b"WC TIME RTC 1\n"]:
            with self.assertRaises(ValueError):
                watch.sync(Port(reply), now)

    def test_delayed_startup_status(self):
        status = b"WC STATUS StickCPlus2 RTC 76378 100\r\n"
        port = Port(status * 2 + b"WC TIME RTC 76379\n")
        watch.identify(port)
        self.assertIn("RTC", watch.sync(port, datetime(2026, 12, 26, 21, 12, 59)))
        self.assertEqual(port.commands, [b"WC STATUS\n", b"WC TIME 211259\n"])
        for query in ("VOICE", "INBOX"):
            expected = b"WC READY" if query == "VOICE" else b"WC INBOX 0"
            port = Port(status * 2 + expected + b"\nWC REC\n")
            self.assertEqual(watch.request(port, query), expected)
            self.assertEqual(port.commands, [f"WC {query}\n".encode()])
            self.assertEqual(port.readline(), b"WC REC\n")
        port = Port(status + b"WC ERROR\nWC READY\n")
        self.assertEqual(watch.request(port, "VOICE"), b"WC ERROR")

    def test_voice(self):
        pcm = array("h", [round(24000 * math.sin(i * math.pi / 20)) for i in range(16000)])
        encoded = encode(pcm)
        self.assertLess(len(encoded), 11520)
        data = watch.wav_bytes(watch.receive(Port(encoded)))
        with wave.open(io.BytesIO(data)) as wav:
            self.assertEqual(wav.getparams()[:4], (1, 2, 16000, 16000))
            output = array("h", wav.readframes(16000))
            if sys.byteorder != "little":
                output.byteswap()
            error = sum(abs(a - b) for a, b in zip(pcm, output)) / len(pcm)
            self.assertLess(error, 500)

    def test_limit(self):
        raw = encode(array("h", [-32768, 32767] * (11 * 8000)))
        self.assertEqual(len(watch.receive(Port(raw))), 10 * 32000)

    def test_incomplete(self):
        raw = encode(array("h", [0] * 1280))
        bad = bytearray(raw)
        bad[40] ^= 1
        for broken in (bad, raw[:50], raw.replace(b"D 1 ", b"D 2 "),
                       raw.replace(b"END 2", b"END 1"), b"WC CANCEL\n",
                       b"WC REC\nWC CANCEL\n", b"WC REC\nWC END 0\n"):
            with self.assertRaises(ValueError):
                watch.receive(Port(broken))

    def test_no_overwrite(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "private.wav"
            watch.write_wav(path, b"first")
            if os.name == "posix":
                self.assertEqual(stat.S_IMODE(path.stat().st_mode) & 0o077, 0)
            with self.assertRaises(FileExistsError):
                watch.write_wav(path, b"second")
            self.assertEqual(path.read_bytes(), b"first")

    @unittest.skipUnless(sys.platform.startswith("linux"), "Linux PTY")
    def test_serial_cli(self):
        # Drive the real CLI over a pseudo-terminal. No board or model required.
        raw = encode(array("h", [123, -456] * 640))
        with ExitStack() as cleanup:
            master, slave = os.openpty()
            cleanup.callback(os.close, master)
            cleanup.callback(os.close, slave)
            path = Path(cleanup.enter_context(tempfile.TemporaryDirectory())) / "memo.wav"
            proc = cleanup.enter_context(subprocess.Popen([
                sys.executable, "-B", watch.__file__, "--port", os.ttyname(slave),
                "voice", "--wav", str(path),
            ], stdout=subprocess.PIPE))
            cleanup.callback(proc.kill)
            for expected, reply in [
                (b"WC STATUS\n", b"WC STATUS StickCPlus RTC 86399 100\r\n"),
                (b"WC VOICE\n", b"WC READY\r\n" + raw),
            ]:
                self.assertTrue(select.select([master], [], [], 10)[0])
                self.assertEqual(os.read(master, 128), expected)
                self.assertEqual(os.write(master, reply), len(reply))
            proc.communicate(timeout=10)
            self.assertEqual(proc.returncode, 0)
            self.assertEqual(path.read_bytes(), watch.wav_bytes(watch.receive(Port(raw))))


if __name__ == "__main__":
    unittest.main()
