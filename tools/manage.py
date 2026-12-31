"""Select WristClock features and prepare an Arduino sketch without opening USB."""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unicodedata

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "examples" / "WristClock"
PROFILE = ROOT / ".local" / "wristclock.json"
OUTPUT = ROOT / "build" / "managed"
BOARDS = {
    "stickc": ("StickC", "m5stack_stickc"),
    "plus": ("StickC Plus", "m5stack_stickc_plus"),
    "plus2": ("StickC Plus2", "m5stack_stickc_plus2"),
    "s3": ("StickS3", "m5stack_sticks3"),
}
APPS = {
    "inbox": "通知と確認コード（PC から USB で受信）",
    "weather": "天気・気温（PC から USB で受信）",
    "battery": "電池の詳細（電圧も表示）",
    "tilt": "傾き（本体のみ）",
    "room": "室温・湿度（外付け ENV IV）",
    "voice": "音声メモ（USB で PC から待機）",
    "steps": "歩数（起動後の推定。消灯中も計測。歩数画面の A で停止）",
    "lift": "手首を上げて点灯（消灯中も計測。表示設定から変更）",
    "sound": "音量計（マイク。音声の保存・送信なし）",
    "motion": "加速度・角速度・センサー温度（本体）",
    "maze": "傾き迷路（本体）",
    "pressure": "気圧（外付け ENV IV）",
    "ble": "スマホ時刻（Android から Bluetooth で日本時間を受信）",
}
FACES = {"digital": "デジタル", "inline": "秒を横並び", "analog": "針と数字"}
ROTATIONS = {"manual": "手動", "wake": "点灯時だけ", "active": "時計表示中も追従"}
DEFAULTS = dict(rotation="manual", style="digital", seconds=True, hour12=False, charge=True)


def checked(board, apps, japanese, display=DEFAULTS):
    if not isinstance(board, str) or board not in BOARDS:
        raise ValueError("対応する機種を選んでください")
    if not isinstance(apps, list) or not all(isinstance(a, str) and a in APPS for a in apps):
        raise ValueError("アプリの指定を確認してください")
    if not isinstance(japanese, bool):
        raise ValueError("メニュー言語の指定を確認してください")
    if (not isinstance(display, dict) or display.keys() != DEFAULTS.keys() or
            any(type(display[k]) is not type(v) for k, v in DEFAULTS.items()) or
            display["rotation"] not in ROTATIONS or display["style"] not in FACES):
        raise ValueError("表示設定を確認してください")
    return {"board": board, "apps": [a for a in APPS if a in apps], "japanese": japanese,
            "display": display.copy()}


def uses_japanese(profile):
    # Preserve the user's menu preference while notifications require the font.
    return profile["japanese"] or "inbox" in profile["apps"]


def load():
    if not PROFILE.exists():
        return None
    try:
        data = json.loads(PROFILE.read_text(encoding="utf-8"))
    except PermissionError as error:
        raise PermissionError(f"{os.path.relpath(PROFILE)} の読み取り権限を確認して再実行してください。") from error
    if not isinstance(data, dict) or set(data) - {"display"} != {"board", "apps", "japanese"}:
        raise ValueError(f"{PROFILE} の設定形式を確認してください")
    return checked(**data)


def save(profile):
    data = json.dumps(checked(**profile), indent=2)
    PROFILE.parent.mkdir(mode=0o700, exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=PROFILE.parent) as tmp:
        pending = Path(tmp) / PROFILE.name
        pending.touch(mode=0o600)
        pending.write_text(data, encoding="utf-8")
        pending.replace(PROFILE)


def read_key(prompt):
    return unicodedata.normalize("NFKC", input(prompt)).strip().lower()


def choose_board(current=None):
    print("\n本体裏面の機種名を確認してください。Plus SE は動作未確認です。")
    for i, (name, _) in enumerate(BOARDS.values(), 1):
        print(f"  {i}  {name}")
    cancel = f"{BOARDS[current][0]} のまま戻る" if current else "終了"
    while True:
        key = read_key(f"機種の番号 / q {cancel} > ")
        if key == "q":
            return current
        if key in ("1", "2", "3", "4"):
            return list(BOARDS)[int(key) - 1]
        print("1～4 の番号を選んで Enter を押してください。")


def wrist_summary(apps):
    items = [a for a in APPS if a in apps and a not in ("voice", "lift")]
    shortcut = next((a for a in ("inbox", "battery", *items) if a in apps), None)
    action = APPS[shortcut].split("（")[0] if shortcut else "割り当てなし"
    section = "一覧" if items else "設定"
    return f"時計で A {section} {len(items) + 3} 件（時刻・表示・戻るを含む）  B {action}"


def clear_screen():
    if sys.stdout.isatty() and os.environ.get("TERM", "dumb") != "dumb":
        print("\033[2J\033[H", end="")


def display_menu(current):
    display = current.copy()
    error = ""
    while True:
        clear_screen()
        print("時計の表示　初期設定（本体の「表示設定 / Display」でも変更可）\n")
        print(f"  1  回転　　　{ROTATIONS[display['rotation']]}（手動 → 点灯時だけ → 時計表示中も追従）")
        print(f"  2  文字盤　　{FACES[display['style']]}（デジタル → 秒を横並び → 針と数字）")
        print(f"  3  秒　　　　{'表示' if display['seconds'] else '非表示'}")
        print(f"  4  時間形式　{'12 時間 AM/PM' if display['hour12'] else '24 時間'}")
        print(f"  5  電池残量　{'表示' if display['charge'] else '非表示'}")
        print("\n自動回転には IMU が必要です。時計で B 長押しなら手動で上下反転。")
        print("秒を非表示にすると横並びも時・分だけになります。")
        if error:
            print(error)
        key = read_key("番号で切替 / Enter で一覧に反映 / q 取消 > ")
        error = ""
        if key == "q":
            return current
        if not key:
            return display
        if key in ("1", "2"):
            field, options = ("rotation", list(ROTATIONS)) if key == "1" else ("style", list(FACES))
            display[field] = options[(options.index(display[field]) + 1) % len(options)]
        elif key in ("3", "4", "5"):
            field = ("seconds", "hour12", "charge")[int(key) - 3]
            display[field] = not display[field]
        else:
            error = "1～5 の番号、Enter、q のいずれかを選んでください。"


def menu():
    warning = ""
    try:
        profile = load()
    except ValueError:
        profile = None
        warning = "保存内容を読めません。s / b で設定を置き換えます。q で元のまま終了。"
        print(f"{os.path.relpath(PROFILE)}  {warning}")
    board = profile["board"] if profile else choose_board()
    apps = set(profile["apps"]) if profile else {"battery"}
    japanese = profile["japanese"] if profile else False
    display = profile["display"] if profile else DEFAULTS.copy()
    message = ""
    while board:
        clear_screen()
        print(f"WristClock  /  {BOARDS[board][0]}")
        style = FACES[display["style"]]
        if display["style"] == "inline" and not display["seconds"]:
            style = "時分のみ"
        print(f"   d  文字盤　{style}  {'12' if display['hour12'] else '24'}h"
              f"  秒{'あり' if display['seconds'] else 'なし'}  残量{'あり' if display['charge'] else 'なし'}"
              f"  回転 {ROTATIONS[display['rotation']]}")
        for i, (app, name) in enumerate(APPS.items(), 1):
            if board == "plus2" and app in ("inbox", "weather"):
                name = name.replace("PC から", "PC・Android から")
            print(f"  {i:2}  [{'x' if app in apps else ' '}] {name}")
        if "inbox" in apps:
            language = "通知を外しても日本語のまま" if japanese else "通知を外すと英字に戻ります"
            print(f"         アプリ名は通知用の日本語で固定（{language}）")
        else:
            cost = "（英字より約161 KB 増）" if board == "plus" else ""
            print(f"   j  [{'x' if japanese else ' '}] アプリ名を日本語にする{cost}")
        print(wrist_summary(apps))
        print("  m アプリなし・英字   a 全部・日本語   t 機種変更   q 保存せず終了")
        print("  s 保存して Arduino IDE 用に作成   b 保存・作成・ビルドして容量確認")
        print("本体への書き込みは行いません。" + ("消灯中の計測は電池を消費します。" if apps & {"steps", "lift"} else ""))
        if warning:
            print(warning)
        if message:
            print(message)
        key = read_key("番号で切替 / 操作を入力して Enter > ")
        message = ""
        if key == "q":
            break
        if key == "d":
            display = display_menu(display)
        elif key == "t":
            board = choose_board(board)
        elif key in ("s", "b"):
            result = checked(board, list(apps), japanese, display)
            try:
                save(result)
            except OSError as error:
                raise ValueError(f"設定を保存できません。{os.path.relpath(PROFILE.parent)} の空き容量と"
                                 "書き込み権限を確認し、make manage で再試行してください。本体は未変更です。") from error
            return result, key == "b"
        elif key in ("a", "m"):
            japanese = key == "a"
            apps = set(APPS) if japanese else set()
        elif key == "j":
            if "inbox" in apps:
                message = "通知には日本語フォントが必要です。1 で通知を外すと言語を選べます。"
            else:
                japanese = not japanese
        elif key in map(str, range(1, len(APPS) + 1)):
            apps.symmetric_difference_update([list(APPS)[int(key) - 1]])
        else:
            message = "一覧の番号か操作を入力してください。"
    return None


def prepare(profile, *, comparison=False):
    profile = checked(**profile)
    base = OUTPUT / profile["board"]
    folder = (base / "compare" if comparison else base) / "WristClock"
    folder.mkdir(parents=True, exist_ok=True)
    options = {app.upper(): app in profile["apps"] for app in APPS}
    options["JAPANESE"] = uses_japanese(profile)
    display = profile["display"]
    options.update(BACKGROUND=True, FACE=list(FACES).index(display["style"]),
                   ROTATION=list(ROTATIONS).index(display["rotation"]),
                   SECONDS=display["seconds"], HOUR12=display["hour12"], CHARGE=display["charge"])
    flags = "".join(f"#define WC_{name} {int(on)}\n" for name, on in options.items())
    config = (SOURCE / "WatchConfig.h").read_text(encoding="utf-8")
    # Finish copying before replacing the previous sketch, especially on a full disk.
    with tempfile.TemporaryDirectory(dir=folder.parent) as tmp:
        stage = Path(tmp)
        for source in SOURCE.iterdir():
            if source.suffix in (".ino", ".h") and source.name != "WatchConfig.h":
                shutil.copyfile(source, stage / source.name)
        (stage / "WatchConfig.h").write_text(flags + config, encoding="utf-8")
        for file in stage.iterdir():
            file.replace(folder / file.name)
    return folder


def build(profile, folder, *, verbose=False):
    board = profile["board"]
    target = "m5stack:esp32:" + BOARDS[board][1]
    work = folder.parent / ("obj-ble" if "ble" in profile["apps"] else "obj")
    command = [os.getenv("ARDUINO_CLI", "arduino-cli"), "compile",
               "--jobs", os.getenv("JOBS", "4"), "--fqbn", target,
               "--build-path", str(work), str(folder)]
    try:
        subprocess.run(command, check=True, text=True, stdout=None if verbose else subprocess.PIPE,
                       stderr=subprocess.STDOUT)
    except subprocess.CalledProcessError as error:
        if error.stdout:
            print(error.stdout, file=sys.stderr)
        raise ValueError("ビルドに失敗しました。ボードとライブラリの準備は docs/watch.md を参照してください。") from error
    except FileNotFoundError as error:
        raise ValueError("arduino-cli が見つかりません。Arduino IDE でもスケッチを開けます。") from error
    # Keep the app image separate from the fixed-size, padded merged image.
    name = "-".join(["WristClock", board, *profile["apps"], "ja" if uses_japanese(profile) else "en"])
    d = profile["display"]
    if d != DEFAULTS:
        name += f"-{d['rotation']}-{d['style']}-" + "".join(str(int(d[k])) for k in ("seconds", "hour12", "charge"))
    image = folder.parent / (name + ".bin")
    with tempfile.TemporaryDirectory(dir=folder.parent) as tmp:
        pending = Path(tmp) / image.name
        shutil.copyfile(work / "WristClock.ino.bin", pending)
        pending.replace(image)
    return image


def main():
    parser = argparse.ArgumentParser(description="時計に入れる機能を選びます。引数なしで対話メニューを開きます。")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--build", action="store_true", help="前回保存した構成をビルド")
    group.add_argument("--compare", choices=BOARDS, help="構成ごとのアプリ容量を比較（保存設定は変更しません）")
    args = parser.parse_args()
    if args.compare:
        variants = [
            ("全部", list(APPS), True),
            ("BLE なし", [a for a in APPS if a != "ble"], True),
            ("BLE・マイクなし", [a for a in APPS if a not in ("ble", "voice", "sound")], True),
            ("電池詳細のみ・日本語", ["battery"], True),
            ("電池詳細のみ・英字", ["battery"], False),
            ("最小構成・英字", [], False),
        ]
        sizes = {}
        for label, apps, japanese in variants:
            print(f"\n{BOARDS[args.compare][0]}  {label}", flush=True)
            profile = checked(args.compare, apps, japanese)
            sizes[label] = build(profile, prepare(profile, comparison=True), verbose=True).stat().st_size
        print("\nアプリ本体のバイト数と全部入りからの削減量")
        for label, size in sizes.items():
            print(f"{size:>10,}  {sizes['全部'] - size:>9,}  {label}")
        return
    if args.build:
        try:
            profile = load()
        except ValueError:
            parser.error("保存内容を読めません。make manage で選び直してください。")
        if not profile:
            parser.error("先に make manage で機種と機能を保存してください")
        compile_now = True
    else:
        choice = menu()
        if not choice:
            return
        profile, compile_now = choice
    board = BOARDS[profile["board"]][0]
    print(f"\n{board} の設定は保存済みです。本体は未変更です。", flush=True)
    try:
        folder = prepare(profile)
    except OSError as error:
        raise ValueError(f"スケッチ作成に失敗しました。以前のファイルは使わず、{os.path.relpath(OUTPUT)} の"
                         "空き容量と書き込み権限を確認し、make selected で再作成してください。") from error
    if profile["board"] == "plus2":
        print("BugPilot などと起動を切り替える Plus2 には通常の書き込みをしないでください。")
    print(f"Arduino IDE 用  {os.path.relpath(folder / 'WristClock.ino')}", flush=True)
    if "ble" in profile["apps"] or profile["board"] == "plus2":
        print("Android 側で tools/phone を開く手順は docs/phone.md を参照してください。")
    if compile_now:
        print(f"{board} をビルド中（初回は数分。Ctrl+C で中止、make selected で再試行）", flush=True)
        try:
            previous = max(folder.parent.glob(f"WristClock-{profile['board']}-*.bin"),
                           key=lambda p: p.stat().st_mtime_ns, default=None)
            before = previous.stat().st_size if previous else None
            image = build(profile, folder)
        except (KeyboardInterrupt, OSError, ValueError) as error:
            reason = "ビルドを中止しました。" if isinstance(error, KeyboardInterrupt) else str(error)
            raise ValueError(f"{reason}\n設定とスケッチは保存済み、本体は未変更です。make selected で再試行できます。") from error
        size = image.stat().st_size
        change = "" if before is None else f"（前回比 {size - before:+,} バイト）"
        print(f"ビルド完了　アプリ本体 {size:,} バイト{change}\n{os.path.relpath(image)}")
    print(f"単独起動の場合は復元手段を確認し、上の .ino を Arduino IDE で開いて {board} に書き込みます。")


if __name__ == "__main__":
    try:
        main()
    except (EOFError, KeyboardInterrupt):
        sys.exit("\n操作を中止しました。")
    except (OSError, ValueError) as error:
        sys.exit(str(error))
