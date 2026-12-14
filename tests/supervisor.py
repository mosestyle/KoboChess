"""Verify pause/resume and independent recovery with disposable sleep processes."""
import os
from pathlib import Path
import signal
import subprocess
import tempfile
import time

root = Path(__file__).resolve().parents[1]


def wait_for(predicate, seconds=9):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if predicate():
            return
        time.sleep(.025)
    raise AssertionError('condition timed out')


def state(pid):
    try:
        return Path(f'/proc/{pid}/stat').read_text().split(') ')[1].split()[0]
    except FileNotFoundError:
        return 'gone'


with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', '-DGUARD_TEST',
                    str(root/'src/guard.c'), '-o', str(base/'guard')], check=True)
    (base/'kobochess').write_text('''#!/usr/bin/python3
import os,time
os.write(int(os.environ['KOBOCHESS_HEARTBEAT']),b'F')
assert os.read(int(os.environ['KOBOCHESS_DISPLAY_REPLY']),1)==b'C'
os.write(int(os.environ['KOBOCHESS_HEARTBEAT']),b'R')
open('ready','w').write(str(os.getpid()))
while True:
    os.write(int(os.environ['KOBOCHESS_HEARTBEAT']),b'.')
    time.sleep(.05)
''')
    (base/'kobochess').chmod(0o755)
    for mode in ('normal', 'gui-kill', 'guard-term', 'guard-kill', 'guard-stop'):
        (base/'ready').unlink(missing_ok=True)
        owners = [subprocess.Popen(['sleep', '60']) for _ in range(2)]
        proc = None
        try:
            env = dict(os.environ, KOBOCHESS_NICKEL_PID=str(owners[0].pid),
                       KOBOCHESS_SICKEL_PID=str(owners[1].pid))
            proc = subprocess.Popen([str(base/'guard')], cwd=base, env=env,
                                    stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
            wait_for(lambda: (base/'ready').exists() and (base/'ready').stat().st_size)
            gui = int((base/'ready').read_text())
            assert all(state(p.pid) == 'T' for p in owners), mode
            if mode == 'normal':
                os.kill(gui, signal.SIGTERM)
            elif mode == 'gui-kill':
                os.kill(gui, signal.SIGKILL)
            else:
                proc.send_signal({'guard-term': signal.SIGTERM, 'guard-kill': signal.SIGKILL,
                                  'guard-stop': signal.SIGSTOP}[mode])
            proc.wait(timeout=9)
            wait_for(lambda: all(state(p.pid) != 'T' for p in owners))
            wait_for(lambda: state(gui) in ('gone', 'Z'))
            assert all(p.poll() is None for p in owners), mode
            print('PASS Nickel and watchdog resumed after', mode)
        finally:
            if proc and proc.poll() is None:
                proc.kill()
                proc.wait()
            for p in owners:
                p.send_signal(signal.SIGCONT)
                p.terminate()
                p.wait()
