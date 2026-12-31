"""USB controls for WristClock. Only open the port specified by the user."""

import argparse
import binascii
import io
import os
import re
import sys
import time
import wave
from datetime import datetime
from pathlib import Path

if __package__:
    from . import companion
else:
    import companion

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
        if message == "STATUS" or not STATUS.fullmatch(reply):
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


def transcribe(model, pcm):
    # Already mono at Whisper's sampling rate. No file decoder is needed.
    import numpy as np

    samples = np.frombuffer(pcm, dtype="<i2").astype(np.float32) / 32768.0
    segments, _ = model.transcribe(samples, language="ja", vad_filter=True)
    return "".join(segment.text for segment in segments).strip()


def temporary_number():
    # Prompt on a terminal only. Never take a number from argv or a pipe.
    import getpass
    import warnings

    if not sys.stdin.isatty():
        raise ValueError("番号は対話端末で入力してください")
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        try:
            number = getpass.getpass("時計に一度表示する番号（4～8 桁）: ")
        except getpass.GetPassWarning:
            raise ValueError("入力の非表示に対応した端末を使ってください") from None
    if not re.fullmatch(r"[0-9]{4,8}", number):
        raise ValueError("半角数字 4～8 桁を指定してください")
    return "CODE " + number


def companion_command(port, args):
    def query(message):
        return request(port, message)

    # identify() already verified the clock. Weather-only builds omit INBOX.
    if args.action in ("notify", "code") or (args.action == "link" and args.app):
        companion.inbox_reply(query("INBOX"))
    if args.action == "link":
        import asyncio
        asyncio.run(companion.link(query, args.app, args.city))
    elif args.action == "weather":
        packet, info = companion.weather(args.city)
        if query(packet) != b"WC WX OK":
            raise ValueError("天気の受信を確認できません")
        print(info)
    else:
        packet = temporary_number() if args.action == "code" else companion.note(args.source, args.text)
        count = companion.inbox_reply(query(packet))
        print(f"受信箱 {count} 件。時計で B を押し、A で開いてください")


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
    note = commands.add_parser("notify", help="短いお知らせを送る")
    note.add_argument("--source", default="PC", help="通知元")
    note.add_argument("text", help="短文（全角 9 字・半角 18 字まで表示）")
    commands.add_parser("code", help="端末で入力した番号を一度だけ表示")
    weather = commands.add_parser("weather", help="指定都市の天気を 1 回取得")
    weather.add_argument("--city", choices=companion.CITIES, default="Tokyo")
    link = commands.add_parser("link", help="USB で指定アプリの新着や天気を受信")
    link.add_argument("--app", type=companion.app_name, action="append", default=[],
                      help="Linux 通知のアプリ名（完全一致、複数指定可）")
    link.add_argument("--city", choices=companion.CITIES, help="天気を 15 分ごとに更新")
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
        if args.model:
            model = load_model(args.model)
    if args.action == "link" and not (args.app or args.city):
        parser.error("--app か --city を指定してください")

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
        if args.action != "voice":
            companion_command(port, args)
            return
        if request(port, "VOICE") != b"WC READY":
            raise ValueError("時計画面でボタンを離してください")
        print("本体の A を長押しし、REC が出たら話してください。離すと終了、B で取消", flush=True)
        try:
            pcm = receive(port)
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
    except KeyboardInterrupt:
        raise SystemExit(130) from None
    except (OSError, ValueError, RuntimeError, ImportError, EOFError) as error:
        raise SystemExit(str(error)) from None
