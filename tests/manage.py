"""Exercise the menu, saved profile and compiler boundary without a device."""

import io
import json
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import manage


class ManagerTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.enterContext(patch.object(manage, "PROFILE", self.root / "profile.json"))
        self.enterContext(patch.object(manage, "OUTPUT", self.root / "out"))
        self.enterContext(patch("sys.stdout", new=io.StringIO()))

    def run_menu(self, *keys):
        with patch("builtins.input", side_effect=keys), patch.object(sys, "argv", ["manage.py"]):
            manage.main()

    def test_save_reload_and_cancel(self):
        self.run_menu("0", "2", "m", "3", "s")
        self.assertEqual(manage.load(), {"board": "plus", "apps": ["battery"], "japanese": False, "display": manage.DEFAULTS})
        folder = manage.OUTPUT / "plus" / "WristClock"
        config = (folder / "WatchConfig.h").read_text()
        self.assertIn("#define WC_VOICE 0", config)
        self.assertIn("#define WC_JAPANESE 0", config)
        self.assertEqual((folder / "WristClock.ino").read_bytes(),
                         (manage.SOURCE / "WristClock.ino").read_bytes())
        self.run_menu("a", "q")
        self.assertEqual(manage.load()["apps"], ["battery"])
        self.assertEqual((folder / "WatchConfig.h").read_text(), config)
        self.run_menu("t", "3", "1", "j", "s")
        self.assertEqual(manage.load(), {"board": "plus2", "apps": ["inbox", "battery"], "japanese": False, "display": manage.DEFAULTS})
        config = manage.OUTPUT / "plus2" / "WristClock" / "WatchConfig.h"
        self.assertIn("#define WC_JAPANESE 1", config.read_text())
        self.run_menu("1", "s")
        self.assertIn("#define WC_JAPANESE 0", config.read_text())
        self.run_menu("j", "1", "1", "s")
        self.assertTrue(manage.load()["japanese"])
        self.assertIn("#define WC_JAPANESE 1", config.read_text())

    def test_first_run_and_undo(self):
        self.run_menu("２", "１", "1", "t", "q", "ｓ")
        self.assertEqual(manage.load(), {"board": "plus", "apps": ["battery"], "japanese": False, "display": manage.DEFAULTS})
        self.assertIn("B 電池の詳細", sys.stdout.getvalue())
        self.run_menu("3", "2", "s")
        self.assertIn("B 天気", sys.stdout.getvalue())
        self.assertEqual(manage.load()["apps"], ["weather"])

    def test_display_upgrade_and_validation(self):
        old = dict(board="plus", apps=["weather"], japanese=False)
        manage.PROFILE.write_text(json.dumps(old))
        self.assertEqual(manage.load()["display"], manage.DEFAULTS)
        self.run_menu("d", "1", "2", "q", "s")
        self.assertEqual(manage.load()["display"], manage.DEFAULTS)
        self.run_menu("d", "1", "2", "2", "3", "4", "5", "", "7", "8", "13", "s")
        saved = manage.load()
        self.assertEqual(saved["display"], dict(rotation="wake", style="analog", seconds=False,
                                                hour12=True, charge=False))
        self.assertEqual(saved["apps"], ["weather", "steps", "lift", "ble"])
        config = (manage.OUTPUT / "plus" / "WristClock/WatchConfig.h").read_text().split("#pragma once")[0]
        for flag in ["ROTATION 1", "FACE 2", "SECONDS 0", "HOUR12 1", "CHARGE 0",
                     "STEPS 1", "BACKGROUND 1", "LIFT 1", "BLE 1", "MOTION 0"]:
            self.assertIn("#define WC_" + flag, config)
        self.run_menu("d", "3", "", "q")
        self.assertEqual(manage.load(), saved)
        for invalid in (None, [], {}, dict(manage.DEFAULTS, rotation="off"),
                        dict(manage.DEFAULTS, style=[]), dict(manage.DEFAULTS, seconds=1)):
            manage.PROFILE.write_text(json.dumps(dict(old, display=invalid)))
            with self.assertRaises(ValueError):
                manage.load()

    def test_random_display(self):
        rng = random.Random(20261231)
        self.run_menu("1", "s")
        for _ in range(50):
            previous = manage.load()
            keys = rng.choices(["", "1", "2", "3", "4", "5", "?"], k=120)
            keys = [key for key in keys if key]
            done, save = rng.choice(["", "q"]), rng.choice(["s", "q"])
            self.run_menu("d", *keys, done, save)
            if save == "s" and done == "":
                d = previous["display"]
                for name, variants, key in (("rotation", list(manage.ROTATIONS), "1"),
                                            ("style", list(manage.FACES), "2")):
                    d[name] = variants[(variants.index(d[name]) + keys.count(key)) % 3]
                for i, flag in enumerate(["seconds", "hour12", "charge"], 3):
                    d[flag] ^= bool(keys.count(str(i)) % 2)
            self.assertEqual(manage.load(), previous)

    def test_repair_only_on_save(self):
        manage.PROFILE.write_text("{bad")
        self.run_menu("2", "q")
        self.assertEqual(manage.PROFILE.read_text(), "{bad")
        self.assertFalse(manage.OUTPUT.exists())
        self.run_menu("2", "s")
        self.assertEqual(manage.load()["board"], "plus")

    def test_failed_build_is_recoverable(self):
        for error in (FileNotFoundError(), KeyboardInterrupt(), subprocess.CalledProcessError(1, "compile")):
            with patch.object(manage.subprocess, "run", side_effect=error), self.assertRaisesRegex(
                    ValueError, "make selected"):
                self.run_menu("2", "b")
            self.assertEqual(manage.load()["board"], "plus")
            self.assertTrue((manage.OUTPUT / "plus" / "WristClock" / "WristClock.ino").is_file())
            self.assertFalse(list(manage.OUTPUT.rglob("*.bin")))

    def test_invalid_profile_is_not_built(self):
        for board, apps, japanese in (("../bad", [], False), ("s3", ["unknown"], True),
                                      ("plus", "room", True), ("plus", [None], False),
                                      ("plus", [], "false")):
            manage.PROFILE.write_text(json.dumps(dict(board=board, apps=apps, japanese=japanese)))
            with self.assertRaises(ValueError):
                manage.load()
        self.assertFalse(manage.OUTPUT.exists())

    def test_storage_failure_and_retry(self):
        self.run_menu("3", "s")
        profile = manage.PROFILE.read_bytes()
        with patch.object(Path, "read_text", side_effect=PermissionError), self.assertRaisesRegex(
                PermissionError, "読み取り権限"):
            self.run_menu("s")
        self.assertEqual(manage.PROFILE.read_bytes(), profile)
        config = manage.OUTPUT / "plus2" / "WristClock" / "WatchConfig.h"
        previous = config.read_bytes()
        with patch.object(Path, "replace", side_effect=PermissionError), self.assertRaisesRegex(
                ValueError, "make manage"):
            self.run_menu("a", "s")
        self.assertEqual(manage.PROFILE.read_bytes(), profile)
        with patch.object(manage.shutil, "copyfile", side_effect=OSError("full")), self.assertRaisesRegex(
                ValueError, "make selected"):
            self.run_menu("a", "s")
        self.assertEqual(manage.load()["apps"], list(manage.APPS))
        self.assertEqual(config.read_bytes(), previous)
        self.run_menu("s")
        self.assertIn("#define WC_VOICE 1", config.read_text())

    def test_random_edits_and_saved_data(self):
        rng = random.Random(20261231)
        self.run_menu("2", "s")
        for _ in range(80):
            saved = manage.load()
            apps = set(saved["apps"])
            japanese = saved["japanese"]
            keys = []
            for _ in range(rng.randrange(80)):
                key = rng.choice([*(str(i) for i in range(1, len(manage.APPS)+1)), *"jma", "0", "", "?", "t"])
                keys.append(key)
                if key == "t":
                    keys.extend(["0", "q"])
                elif key.isdigit() and 1 <= int(key) <= len(manage.APPS):
                    apps ^= {list(manage.APPS)[int(key) - 1]}
                elif key == "j" and "inbox" not in apps:
                    japanese = not japanese
                elif key in ("m", "a"):
                    japanese = key == "a"
                    apps = set(manage.APPS) if japanese else set()
            keys.append(rng.choice(["q", "s"]))
            self.run_menu(*keys)
            if keys[-1] == "s":
                saved.update(apps=[a for a in manage.APPS if a in apps], japanese=japanese)
            self.assertEqual(manage.load(), saved, keys)
            config = (manage.OUTPUT / "plus" / "WristClock" / "WatchConfig.h").read_text().splitlines()
            for name in manage.APPS:
                self.assertIn(f"#define WC_{name.upper()} {int(name in saved['apps'])}", config[:len(manage.APPS)+1], keys)
            font = saved["japanese"] or "inbox" in saved["apps"]
            self.assertIn(f"#define WC_JAPANESE {int(font)}", config[:len(manage.APPS)+1], keys)

    def test_compile_uses_selected_board_and_app_image(self):
        def compile_sketch(cmd, check, **kwargs):
            self.assertTrue(check)
            self.assertEqual(cmd[1], "compile")
            self.assertNotIn("--upload", cmd)
            self.assertEqual(cmd[cmd.index("--fqbn") + 1], "m5stack:esp32:m5stack_sticks3")
            work = Path(cmd[cmd.index("--build-path") + 1])
            work.mkdir(exist_ok=True)
            (work / "WristClock.ino.bin").write_bytes(b"app")
            (work / "WristClock.ino.merged.bin").write_bytes(b"merged")

        with patch.object(manage.subprocess, "run", side_effect=compile_sketch) as compiler:
            self.run_menu("4", "m", "b")
            sketch = manage.OUTPUT / "s3" / "WristClock" / "WatchConfig.h"
            config = sketch.read_bytes()
            self.assertEqual((sketch.parent.parent / "WristClock-s3-en.bin").read_bytes(), b"app")
            with patch.object(sys, "argv", ["manage.py", "--compare", "s3"]):
                manage.main()
            self.assertEqual(compiler.call_count, 7)
            self.assertEqual(sketch.read_bytes(), config)
            self.assertEqual(manage.load()["apps"], [])
            self.run_menu("1", "b")
            self.assertIn("前回比 +0 バイト", sys.stdout.getvalue())
            self.assertTrue((sketch.parent.parent / "WristClock-s3-inbox-ja.bin").exists())


if __name__ == "__main__":
    unittest.main()
