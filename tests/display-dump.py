"""Check real pixel conversion, row stride, pan offsets and bounds without a panel."""
import json
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', '-O2', str(root/'src/display_dump.c'),
                    '-o', str(base/'display-dump')], check=True)
    subprocess.run([str(base/'display-dump'), '--self-test'], cwd=base, check=True)
    assert (base/'diagnostic-frame.ppm').read_bytes() == b'P6\n2 1\n255\n\xff\0\0\0\xff\0'
    meta = json.loads((base/'diagnostic-frame.json').read_text())
    assert meta['stride'] == 16 and meta['xoffset'] == meta['yoffset'] == 1
    assert meta['red_offset'] == 16 and meta['width'] == 2 and meta['height'] == 1
    raw = (base/'diagnostic-frame.raw').read_bytes()
    assert len(raw) == 32 and raw[20:28] == b'\0\0\xff\0\0\xff\0\0'
    assert meta['alpha_length'] == 0 and meta['red_length'] == 8
    print('PASS framebuffer channel order, padded rows, pan offsets and invalid bounds')
