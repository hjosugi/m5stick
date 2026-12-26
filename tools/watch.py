"""USB controls for WristClock. Only open the port specified by the user."""

import argparse
import binascii
import io
import os
import re
import sys
import time
import unicodedata
import wave
from datetime import datetime
from pathlib import Path

RATE = 16000
FRAME = 320  # 40 ms, two IMA ADPCM samples per byte
LIMIT = 250
STATUS = re.compile(rb"WC STATUS (StickC|StickCPlus|StickCPlus2|StickS3) (RTC|RAM) (-?\d+) (-?\d+)")
ADAPTERS = {
    (0x0403, 0x6001): "StickC / Plus / Plus SE",
    (0x1A86, 0x55D4): "StickC Plus2",
    (0x303A, 0x1001): "StickS3",
}


def candidates(ports):
    for port in ports:
        board = ADAPTERS.get((port.vid, port.pid))
        if board:
            yield f"{port.device}  {port.vid:04x}:{port.pid:04x}  候補 {board}"


def send(port, message):
    port.write(f"WC {message}\n".encode("ascii"))


def line(port, timeout):
    deadline = time.monotonic() + timeout
    data = bytearray()
    while time.monotonic() < deadline and len(data) <= 96:
        ch = port.read(1)
        if ch == b"\n":
            return bytes(data).removesuffix(b"\r")
        data.extend(ch)
    raise ValueError("本体からの応答が途切れました")


def identify(port):
    # Some USB adapters reset the board on open. Retry only the status query.
    deadline = time.monotonic() + 6
    while time.monotonic() < deadline:
        send(port, "STATUS")
        try:
            match = STATUS.fullmatch(line(port, 1))
        except ValueError:
            continue
        if match:
            board, source, sec, battery = match.groups()
            s, level = int(sec), int(battery)
            if -1 <= s < 86400 and -1 <= level <= 100:
                stamp = f"{s // 3600:02}:{s // 60 % 60:02}:{s % 60:02}" if s >= 0 else "未設定"
                charge = f"{level}%" if level >= 0 else "不明"
                return f"{board.decode()}  {source.decode()} {stamp}  電池 {charge}"
        # Drain boot messages without queuing another request per line.
        time.sleep(0.1)
        port.reset_input_buffer()
    raise ValueError("WristClock を確認できません。機種、ポート、起動中のアプリを確認してください")


def request(port, message):
    # Opening a Plus2 resets it. Several startup STATUS requests may be
    # answered together once setup() finishes. Skip only those replies and
    # never resend a clock change or microphone request.
    send(port, message)
    deadline = time.monotonic() + 2
    while True:
        reply = line(port, deadline - time.monotonic())
        if not STATUS.fullmatch(reply):
            return reply


def sync(port, now):
    reply = re.fullmatch(rb"WC TIME (RTC|RAM) (\d+)", request(port, now.strftime("TIME %H%M%S")))
    expected = now.hour * 3600 + now.minute * 60 + now.second
    if not reply or int(reply[2]) not in (expected, (expected + 1) % 86400):
        raise ValueError("時刻を確認できません。時計画面で試してください")
    return f"{reply[1].decode()} に {now:%H:%M:%S} を設定しました"


def receive(port):
    import audioop

    if line(port, 17) != b"WC REC":
        raise ValueError("録音を開始せずに終了しました")
    state = None
    pcm = bytearray()
    for number in range(LIMIT + 1):
        header = line(port, 2)
        if header == b"WC CANCEL":
            raise ValueError("録音を取り消したか、マイクを開始できませんでした")
        if number and header == f"WC END {number}".encode():
            return pcm
        match = re.fullmatch(rb"D (\d+) (\d+)", header)
        if not match or int(match[1]) != number or number == LIMIT:
            raise ValueError("音声フレームの順番または件数が不正です")
        data = port.read(FRAME)
        if len(data) != FRAME or binascii.crc_hqx(data, 0xffff) != int(match[2]):
            raise ValueError("受信した音声が破損しています")
        raw, state = audioop.adpcm2lin(data, 2, state)
        pcm.extend(raw if sys.byteorder == "little" else audioop.byteswap(raw, 2))
    raise ValueError("音声が長すぎます")


def wav_bytes(pcm):
    buffer = io.BytesIO()
    with wave.open(buffer, "wb") as out:
        out.setparams((1, 2, RATE, 0, "NONE", ""))
        out.writeframes(pcm)
    return buffer.getvalue()


def write_wav(path, data):
    # Never overwrite an existing recording. Do not inherit a permissive umask.
    with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "wb") as out:
        out.write(data)


def load_model(directory):
    if not all((directory / name).is_file() for name in ("model.bin", "config.json", "tokenizer.json")):
        raise ValueError("--model には取得済みの多言語版 faster-whisper モデルのディレクトリを指定してください")
    from faster_whisper import WhisperModel

    return WhisperModel(str(directory.resolve()), device="cpu", compute_type="int8", local_files_only=True)


def transcribe(model, pcm, *, timer=False):
    # Already mono at Whisper's sampling rate. No file decoder is needed.
    import numpy as np

    samples = np.frombuffer(pcm, dtype="<i2").astype(np.float32) / 32768.0
    # A short duration needs only one decoding pass. Keep the normal search
    # for free-form voice memos.
    options = {"beam_size": 1, "temperature": 0.0} if timer else {}
    segments, _ = model.transcribe(samples, language="ja", vad_filter=True, **options)
    return "".join(segment.text for segment in segments).strip()


def timer_seconds(text):
    """Accept a single Japanese duration. Never interpret a transcript as code."""
    text = unicodedata.normalize("NFKC", text)
    text = re.sub(r"\s+", "", text).rstrip("。.!！")
    digits = "一二三四五六七八九"
    number = rf"(?:[0-9]{{1,2}}|[{digits}]?十[{digits}]?|[{digits}])"
    match = re.fullmatch(
        rf"(?:タイマー[をは]?、?)?(?:({number})分(半)?)?(?:({number})秒)?"
        r"(?:(?:の)?タイマー)?(?:に|で|を)?(?:セット|設定|開始)?(?:して)?(?:ください|下さい|お願い(?:します)?)?",
        text,
    )
    if not match or not (match[1] or match[3]) or (match[2] and match[3]):
        raise ValueError("時間を一つだけ指定してください。例「3分のタイマー」「1分30秒」")

    def value(token):
        if not token:
            return 0
        if token.isdecimal():
            return int(token)
        if "十" in token:
            tens, units = token.split("十")
            return (value(tens) or 1) * 10 + value(units)
        return digits.index(token) + 1

    minutes = value(match[1])
    seconds = 30 if match[2] else value(match[3])
    duration = minutes * 60 + seconds
    if duration == 0 or minutes >= 60 or seconds >= 60:
        raise ValueError("1 秒から 59 分 59 秒までを分と秒で指定してください")
    return duration


def confirm_timer(port, text):
    seconds = timer_seconds(text)
    send(port, f"TIMER {seconds}")
    if line(port, 2) != f"WC CONFIRM {seconds}".encode():
        raise ValueError("本体でタイマーの候補を確認できませんでした")
    print(f"{seconds // 60:02}:{seconds % 60:02}　本体の A で開始、B で取消", flush=True)
    reply = line(port, 17)
    if reply == b"WC CANCEL":
        print("タイマーを取り消しました")
    elif reply == f"WC START {seconds}".encode():
        print("タイマーを開始しました")
    else:
        raise ValueError("開始状態を確認できません。本体の表示を確認してください")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="WristClock の USB ポート")
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("ports", help="ポートを開かずに USB ID が合う候補を表示")
    commands.add_parser("status", help="機種・時刻・電池残量を確認")
    commands.add_parser("sync", help="PC のローカル時刻で時分秒を合わせる")
    voice = commands.add_parser("voice", help="本体の A 長押しで 1 回だけ録音")
    voice.add_argument("--wav", type=Path, help="新規 WAV ファイルに保存")
    voice.add_argument("--model", type=Path, help="ローカルの faster-whisper で日本語を認識")
    timer = commands.add_parser("timer", help="日本語でタイマーの時間を指定し、本体の A で開始")
    timer.add_argument("--model", type=Path, required=True, help="ローカルの faster-whisper モデル")
    args = parser.parse_args()
    if args.action == "ports":
        from serial.tools import list_ports

        print("\n".join(candidates(sorted(list_ports.comports()))) or "既知の USB ID の候補なし")
        return
    if not args.port:
        parser.error("対象のポートを --port で指定してください")
    model = None
    if args.action == "voice":
        if not args.wav and not args.model:
            parser.error("音声の使い道を --wav または --model で選んでください")
        if args.wav and (args.wav.exists() or not args.wav.parent.is_dir()):
            parser.error("既存ディレクトリ内の新しいファイル名を指定してください")
    if args.action in ("voice", "timer") and args.model:
        model = load_model(args.model)

    import serial

    port = serial.Serial(baudrate=115200, timeout=0.2, write_timeout=1, exclusive=True)
    port.port = args.port
    port.dtr = port.rts = False
    with port:
        print(identify(port))
        if args.action == "status":
            return
        if args.action == "sync":
            print(sync(port, datetime.now()))
            return
        is_timer = args.action == "timer"
        if request(port, "VOICE TIMER" if is_timer else "VOICE") != b"WC READY":
            raise ValueError("時計画面でボタンを離してください。音声タイマーには未使用のタイマーが必要です")
        print("本体の A を長押しし、REC が出たら話してください。離すと終了、B で取消", flush=True)
        try:
            pcm = receive(port)
            if is_timer:
                text = transcribe(model, pcm, timer=True)
                print(text or "音声を認識できませんでした")
                confirm_timer(port, text)
                return
        except (KeyboardInterrupt, ValueError, ImportError, RuntimeError):
            send(port, "CANCEL")
            raise
    if args.wav:
        write_wav(args.wav, wav_bytes(pcm))
        print(f"{args.wav} に保存しました")
    if model:
        print(transcribe(model, pcm) or "音声を認識できませんでした")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, ImportError) as error:
        raise SystemExit(str(error)) from None
