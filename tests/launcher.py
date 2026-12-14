"""Exercise the actual launch script and Linux supervisor without a panel or Nickel."""
from pathlib import Path
import os
import signal
import subprocess
import tempfile
import time

root = Path(__file__).resolve().parents[1]
launcher = (root / "install/.adds/kobochess/launch.sh").read_text()
assert "kill " not in launcher and "killall" not in launcher
with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    version = base / "version"
    lock = base / "lock"
    script = (launcher.replace("/mnt/onboard/.adds/kobochess", tmp)
              .replace("/mnt/onboard/.kobo/version", str(version))
              .replace("/tmp/kobochess.lock", str(lock))
              .replace("KOBOCHESS_NICKEL_PID=$(pidof nickel)", "KOBOCHESS_NICKEL_PID=1")
              .replace("KOBOCHESS_SICKEL_PID=$(pidof sickel || true)", "KOBOCHESS_SICKEL_PID=")
              .replace("export KOBOCHESS_NICKEL_PID KOBOCHESS_SICKEL_PID", "unset KOBOCHESS_NICKEL_PID KOBOCHESS_SICKEL_PID"))
    (base / "launch.sh").write_text(script)
    subprocess.run(["cc", "-Wall", "-Werror", "-DGUARD_TEST", str(root / "src/guard.c"),
                    "-o", str(base / "guard")], check=True)
    for name in ("stockfish", "qt/plugins/platforms/libkobo.so", "qt/lib/libQt5Widgets.so.5",
                 "qt/lib/fonts/DejaVuSans.ttf"):
        f = base / name
        f.parent.mkdir(parents=True, exist_ok=True)
        f.write_text("test")
        f.chmod(0o755)
    child = base / "kobochess"
    child.write_text("""#!/usr/bin/python3
import os, time, signal
assert os.getenv('QT_QPA_PLATFORM').startswith('kobo:bpp=32')
assert os.getenv('KOBOCHESS_DATA') == os.getcwd()
mode = os.environ['TEST_MODE']
with open("ready", "w") as f: f.write(str(os.getpid()))
if mode == 'crash': os.kill(os.getpid(),signal.SIGKILL)
if mode == 'hang':
    signal.signal(signal.SIGTERM,signal.SIG_IGN)
    time.sleep(20)
if mode == 'run':
    while True:
        os.write(int(os.environ['KOBOCHESS_HEARTBEAT']),b'.')
        time.sleep(0.05)
""")
    child.chmod(0o755)
    def start(mode):
        return subprocess.Popen(["/bin/sh", "launch.sh"], cwd=tmp, env=dict(os.environ, TEST_MODE=mode))

    version.write_text("serial,build,5.0.0,other")
    assert start("normal").wait(5) == 0
    version.write_text("serial,build,4.46.23852,other")
    lock.write_text("abandoned")
    for mode, expected in (("normal", 0), ("crash", 137), ("hang", 137)):
        assert start(mode).wait(6) == expected
        assert "restored" in (base / "launch.log").read_text()
    for sig in (signal.SIGTERM, signal.SIGKILL):
        (base / "ready").unlink()
        proc = start("run")
        try:
            for _ in range(100):
                if (base / "ready").exists() and (base / "ready").stat().st_size:
                    break
                time.sleep(.02)
            pid = int((base / "ready").read_text())
            assert start("normal").wait(5) != 0
            proc.send_signal(sig)
            assert proc.wait(6) == (143 if sig == signal.SIGTERM else -9)
            for _ in range(100):
                status = Path(f"/proc/{pid}/stat")
                if not status.exists() or status.read_text().split()[2] == "Z":
                    break
                time.sleep(.02)
            else:
                raise AssertionError("child still running")
        finally:
            if proc.poll() is None:
                proc.terminate()
                proc.wait(5)
        for _ in range(150):
            if subprocess.run(["flock", "-n", str(lock), "true"]).returncode == 0:
                break
            time.sleep(.02)
        else:
            raise AssertionError("recovery kept the lock")
        assert start("normal").wait(5) == 0
    child.chmod(0o644)
    assert start("normal").wait(5) != 0
    print("PASS firmware, mount, duplicate/stale lock, normal exit, crash, hang, TERM, KILL, restart")
