"""Test the real generated flags without modifying the user's saved sketch."""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import random
import shlex
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import manage


def selected(mask):
    return [app for i, app in enumerate(manage.APPS) if mask & (1 << i)]


def run(config):
    exe = config.with_suffix(".test")
    command = [*shlex.split(os.getenv("CXX", "g++")), "-std=c++17", "-Wall", "-Wextra",
               "-Werror", "-pedantic", "-include", config, Path(__file__).with_name("watch.cpp"),
               "-o", exe]
    subprocess.run(command, check=True)
    subprocess.run([exe], check=True)


def main():
    count = 1 << len(manage.APPS)
    for mask in range(count):
        apps = selected(mask)
        assert manage.checked("plus", apps, False)["apps"] == apps
        items = len(set(apps) - {"voice", "lift"}) + 3
        assert f" {items} 件" in manage.wrist_summary(apps)
    print(f"{count} menu combinations passed", flush=True)

    # Minimal, all, each app alone, each app omitted, then repeatable mixtures.
    masks = [0, count - 1]
    for i in range(len(manage.APPS)):
        masks.extend([1 << i, (count - 1) ^ (1 << i)])
    masks.extend(random.Random(20261231).sample(range(count), 20))
    (manage.ROOT / "build").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=manage.ROOT / "build") as tmp:
        manage.OUTPUT = Path(tmp)
        configs = []
        for mask in sorted(set(masks)):
            display = dict(manage.DEFAULTS, style=list(manage.FACES)[mask % 3],
                           rotation=list(manage.ROTATIONS)[mask // 3 % 3], seconds=bool(mask & 64))
            folder = manage.prepare(manage.checked("plus", selected(mask), False, display))
            config = manage.OUTPUT / f"profile-{mask}.h"
            (folder / "WatchConfig.h").replace(config)
            configs.append(config)
        with ThreadPoolExecutor(max_workers=int(os.getenv("JOBS", "4"))) as workers:
            list(workers.map(run, configs))
    print(f"{len(configs)} generated profiles passed, 20000 events each")


if __name__ == "__main__":
    main()
