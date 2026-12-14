"""Verify Linux parent death handling with a stalled engine in a resumed game."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

with tempfile.TemporaryDirectory() as tmp:
    save = Path(tmp, "game.json")
    save.write_text(json.dumps({"version": 1, "ai": True, "human": 1, "moves": ["e2e4"]}))
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", KOBOCHESS_DATA=tmp,
               KOBOCHESS_ENGINE=sys.argv[2], FAKE_MODE="timeout")
    app = subprocess.Popen([sys.argv[1]], env=env)
    try:
        for _ in range(250):
            tasks = Path(f"/proc/{app.pid}/task")
            for entry in tasks.glob("*/children"):
                try:
                    children = entry.read_text().split()
                except (FileNotFoundError, ProcessLookupError):
                    continue
                if children:
                    engine = Path("/proc", children[0])
                    if (engine / "exe").resolve() == Path(sys.argv[2]).resolve():
                        break
            else:
                time.sleep(.02)
                continue
            break
        else:
            raise RuntimeError("no engine started on resume")
    finally:
        app.kill()
        app.wait(timeout=3)
    for _ in range(100):
        try:
            if (engine / "stat").read_text().split()[2] == "Z":
                break
        except (FileNotFoundError, ProcessLookupError):
            break
        time.sleep(.02)
    else:
        raise RuntimeError("engine survived abrupt GUI exit")
    assert json.loads(save.read_text())["moves"] == ["e2e4"]
