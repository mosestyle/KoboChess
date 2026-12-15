"""Add current documentation to a verified ARM archive without changing binaries."""
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import zipfile

root = Path(__file__).resolve().parents[1]
source, output = map(Path, sys.argv[1:3])
repo = root / 'build/publish'
build_commit = 'e72cca3'
# Documentation may advance after a build. Executable source must match it.
subprocess.run(['git', '-C', str(repo), 'diff', '--exit-code', build_commit, 'HEAD', '--',
                'src', 'install', 'tests/launcher.py', 'tests/supervisor.py',
                'scripts/arm.sh', 'scripts/qt.sh', 'scripts/inputs.patch', 'scripts/quiet-display.patch',
                'CMakeLists.txt', 'KoboChess.pro'], check=True)
with zipfile.ZipFile(source) as archive:
    assert archive.testzip() is None
    contents = {n: archive.read(n) for n in archive.namelist()}
    manifest = dict((name, digest) for digest, name in
                    (line.split('  ', 1) for line in contents.pop('SHA256SUMS').decode().splitlines()))
    assert set(contents) == set(manifest)
    assert all(hashlib.sha256(data).hexdigest() == manifest[name] for name, data in contents.items())
runtime = {n: data for n, data in contents.items() if n.startswith('.adds/')}
contents['README.md'] = (repo/'README.md').read_bytes()
contents['LICENSE'] = (repo/'LICENSE').read_bytes()
contents['licenses/KoboChess-GPL3.txt'] = contents['LICENSE']
contents['licenses/KoboChess-NOTICE.txt'] = (
    'KoboChess, Copyright (C) 2026 mosestyle. GPL-3.0-or-later.\n'
    'This license applies to the KoboChess project code included in both source archives.\n'
    'Earlier license-pending statements in archived project documentation are superseded.\n'
    'Bundled third-party components retain their own license terms and notices.\n').encode()
for path in (repo/'docs/screenshots').glob('*.png'):
    contents[path.relative_to(repo).as_posix()] = path.read_bytes()
for path in (repo/'extras').glob('*'):
    if path.is_file():
        contents[path.relative_to(repo).as_posix()] = path.read_bytes()
files = subprocess.check_output(['git', '-C', str(repo), 'ls-files', '-z']).decode().split('\0')
buffer = io.BytesIO()
with tarfile.open(fileobj=buffer, mode='w:gz') as archive:
    for name in sorted(filter(None, files)):
        data = (repo/name).read_bytes()
        entry = tarfile.TarInfo('KoboChess/' + name)
        entry.size = len(data)
        entry.mode = 0o644
        archive.addfile(entry, io.BytesIO(data))
contents['project-update.tar.gz'] = buffer.getvalue()
contents['BUILD.json'] = json.dumps({
    'version': '0.3.6',
    'binary_commit': subprocess.check_output(['git', '-C', str(repo), 'rev-parse', build_commit]).decode().strip(),
    'documentation_commit': subprocess.check_output(['git', '-C', str(repo), 'rev-parse', 'HEAD']).decode().strip(),
    'arm_workflow': 'https://github.com/mosestyle/KoboChess/actions/runs/49521519195',
    'desktop_workflow': 'https://github.com/mosestyle/KoboChess/actions/runs/49521518113',
    'sources': 'sources.tar.gz contains the sources used for the ARM build and bundled dependencies. '
               'project-update.tar.gz adds current project documentation and screenshots.',
    'hardware_regression': 'Original grayscale output retained. Automatic flashing disabled; manual Refresh '
                           'still flashes. Owner confirmed 0.3.6 works well on Clara BW. Earlier ghosting is not confirmed resolved.',
    'license': 'GPL-3.0-or-later for KoboChess. Dependencies retain their own terms.'
}, indent=2).encode() + b'\n'
contents['SHA256SUMS'] = ''.join(hashlib.sha256(data).hexdigest() + '  ' + name + '\n'
                                for name, data in sorted(contents.items())).encode()
output.parent.mkdir(parents=True, exist_ok=True)
assert source.resolve() != output.resolve()
with zipfile.ZipFile(output, 'w') as archive:
    for name, data in sorted(contents.items()):
        assert not name.startswith('/') and '..' not in Path(name).parts
        entry = zipfile.ZipInfo(name)
        entry.external_attr = 0o100644 << 16
        archive.writestr(entry, data, compress_type=zipfile.ZIP_STORED if name.endswith('.gz')
                         else zipfile.ZIP_DEFLATED)
with zipfile.ZipFile(output) as archive:
    assert archive.testzip() is None
    assert all(archive.read(name) == data for name, data in runtime.items())
    assert not any(name.endswith('/game.json') for name in archive.namelist())
digest = hashlib.sha256(output.read_bytes()).hexdigest()
Path(str(output)+'.sha256').write_text(digest + '  ' + output.name + '\n', encoding='ascii')
print('PASS checksums, CRC and unchanged runtime.', len(contents), 'files.', digest)
