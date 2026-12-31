"""PC-side data for WristClock. All network and desktop access is opt-in."""
import asyncio
import json
import re
import time
import unicodedata
from urllib.parse import urlencode
from urllib.request import urlopen

# Approximate city centres, never the location of the PC.
CITIES = {
    "Sapporo": (43.06, 141.35), "Sendai": (38.27, 140.87),
    "Tokyo": (35.68, 139.76), "Yokohama": (35.44, 139.64),
    "Niigata": (37.92, 139.04), "Kanazawa": (36.56, 136.66),
    "Nagoya": (35.18, 136.91), "Kyoto": (35.01, 135.77),
    "Osaka": (34.69, 135.50), "Kobe": (34.69, 135.20),
    "Hiroshima": (34.39, 132.46), "Takamatsu": (34.34, 134.05),
    "Fukuoka": (33.59, 130.40), "Kagoshima": (31.60, 130.56),
    "Naha": (26.21, 127.68),
}
SKIES = ("晴れ", "曇り", "霧", "雨", "雪", "雷雨")
WMO = ((0, 1), (2, 3), (45, 48), (51, 53, 55, 56, 57, 61, 63, 65, 66, 67, 80, 81, 82),
       (71, 73, 75, 77, 85, 86), (95, 96, 99))


def weather_packet(city, data, now):
    try:
        current = data["current"]
        units = data["current_units"]
        if (units["temperature_2m"], units["relative_humidity_2m"], units["time"]) != ("°C", "%", "unixtime"):
            raise ValueError
        temperature = current["temperature_2m"]
        rh = current["relative_humidity_2m"]
        stamp = current["time"]
        code = current["weather_code"]
        if type(temperature) not in (int, float) or not -90 <= temperature <= 65:
            raise ValueError
        if type(rh) is not int or not 0 <= rh <= 100 or type(stamp) is not int or type(code) is not int:
            raise ValueError
        age = int(now) - stamp
        if not 0 <= age < 3600 or city not in CITIES:
            raise ValueError
        kind = next(i for i, codes in enumerate(WMO) if code in codes)
    except (KeyError, StopIteration, TypeError, ValueError):
        raise ValueError("天気の時刻、単位、値を確認できません。PC の時刻も確認してください") from None
    return (f"WX {city} {round(temperature * 10)} {rh} {kind} {age}",
            f"{city} {SKIES[kind]} {temperature:.1f}℃ {rh}%  {age // 60}分前  Open-Meteo")


def weather(city):
    lat, lon = CITIES[city]
    query = urlencode({"latitude": lat, "longitude": lon, "timeformat": "unixtime",
                       "current": "temperature_2m,relative_humidity_2m,weather_code"}, safe=",")
    with urlopen(f"https://api.open-meteo.com/v1/forecast?{query}", timeout=8) as response:
        data = json.loads(response.read(65536))
    return weather_packet(city, data, time.time())


def display_line(text):
    """Fit one line of the smallest Japanese font without splitting UTF-8."""
    result = []
    width = 0
    for ch in " ".join(unicodedata.normalize("NFKC", text).split()):
        if not re.fullmatch(r"[ -~\u3000-\u30ff\u4e00-\u9fff\uff01-\uff5e]", ch):
            ch = "?"
        width += 1 if ch.isascii() else 2
        if width > 18:
            break
        result.append(ch)
    if not result:
        raise ValueError("空の通知は送れません")
    return "".join(result)


def note(source, message):
    return f"NOTE {display_line(source).encode().hex()} {display_line(message).encode().hex()}"


def inbox_reply(reply):
    if not re.fullmatch(rb"WC INBOX [0-4]", reply):
        raise ValueError("通知を確認できません。時計画面とファームの版を確認してください")
    return int(reply[-1:])


def app_name(name):
    if not re.fullmatch(r"[\w. +\-]{1,64}", name) or not name.strip():
        raise ValueError("通知元のアプリ名には文字・数字・空白・.・+・- を使えます")
    return name


async def listen(apps, queue):
    # A dedicated monitor with one exact rule per application. No fallback to
    # an unfiltered subscription. Never use the supplied summary, body or hints.
    from dbus_next import Message, MessageType
    from dbus_next.aio import MessageBus

    if not apps:
        raise ValueError("受信するアプリを指定してください")
    iface = "org.freedesktop.Notifications"
    path = "/org/freedesktop/Notifications"
    rules = [f"type='method_call',path='{path}',interface='{iface}',member='Notify',arg0='{app_name(a)}'"
             for a in sorted(set(apps))]
    bus = await MessageBus().connect()

    def received(msg):
        if msg.message_type != MessageType.METHOD_CALL:
            return False
        if (msg.path == path and msg.interface == iface and msg.member == "Notify" and
                msg.signature == "susssasa{sv}i" and msg.body[0] in apps):
            if queue.full():
                queue.get_nowait()
            queue.put_nowait(msg.body[0])
        return True

    bus.add_message_handler(received)
    reply = await bus.call(Message(destination="org.freedesktop.DBus", path="/org/freedesktop/DBus",
                                   interface="org.freedesktop.DBus.Monitoring", member="BecomeMonitor",
                                   signature="asu", body=[rules, 0]))
    if reply.message_type != MessageType.METHOD_RETURN:
        bus.disconnect()
        raise ValueError("デスクトップが選択した通知の購読を許可しませんでした")
    return bus


async def link(request, apps, city):
    queue = asyncio.Queue(maxsize=4)
    bus = await listen(apps, queue) if apps else None
    try:
        print("USB 連携中。Ctrl-C で終了します", flush=True)
        next_weather = 0
        while True:
            if bus and not bus.connected:
                raise ValueError("デスクトップとの接続が切れました")
            if city and time.monotonic() >= next_weather:
                next_weather = time.monotonic() + 900
                try:
                    packet, info = await asyncio.to_thread(weather, city)
                except (OSError, ValueError):
                    print("天気を取得できません。15 分後に再試行します", flush=True)
                else:
                    if request(packet) != b"WC WX OK":
                        raise ValueError("天気の受信を確認できません")
                    print(info, flush=True)
            try:
                name = await asyncio.wait_for(queue.get(), timeout=5)
            except asyncio.TimeoutError:
                if apps:
                    inbox_reply(request("INBOX"))
                elif not request("STATUS").startswith(b"WC STATUS "):
                    raise ValueError("時計の状態を確認できません")
                continue
            reply = request(note(name, "新着通知"))
            if reply != b"WC ERROR":
                inbox_reply(reply)
                print("選択アプリの新着を送りました", flush=True)
    finally:
        if bus:
            bus.disconnect()
