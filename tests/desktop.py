"""Run with dbus-run-session. Only synthetic app names and messages are used."""
import asyncio
import sys
from pathlib import Path
from dbus_next import Message, MessageFlag
from dbus_next.aio import MessageBus

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import companion


async def test():
    sender = await MessageBus().connect()
    queue = asyncio.Queue(maxsize=4)
    monitor = await companion.listen(["WatchTest"], queue)
    try:
        for name in ("Other", "WatchTest"):
            await sender.send(Message(
                destination="org.freedesktop.Notifications",
                path="/org/freedesktop/Notifications", interface="org.freedesktop.Notifications",
                member="Notify", flags=MessageFlag.NO_REPLY_EXPECTED,
                signature="susssasa{sv}i", body=[name, 0, "", "Example", "Example body", [], {}, 0]))
        assert await asyncio.wait_for(queue.get(), 3) == "WatchTest"
        assert queue.empty()
        assert monitor.connected
        print("Selected desktop app only, no notification text forwarded")
    finally:
        sender.disconnect()
        monitor.disconnect()


if __name__ == "__main__":
    asyncio.run(test())
