"""Apply the two verified Thumb branch changes to the original 0.3.0 QPA.

Equivalent source change: keep the fcntl failure fatal in KoboKeyHandler,
but allow a failed button grab. Touch grabbing stays mandatory.
Only accepts the exact original plugin distributed in the local test ZIP.
Requires capstone and pyelftools for instruction and symbol verification.
"""
import hashlib
import io
from pathlib import Path
import zipfile
from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB
from elftools.elf.elffile import ELFFile

ROOT = Path(__file__).resolve().parents[1]
NAME = '.adds/kobochess/qt/plugins/platforms/libkobo.so'
with zipfile.ZipFile(ROOT / 'build/dist/KoboChess-v0.3.0-KoboClaraBW.zip') as archive:
    original = archive.read(NAME)
elf = ELFFile(io.BytesIO(original))
symbol = next(s for s in elf.get_section_by_name('.dynsym').iter_symbols()
              if s.name == '_ZN14KoboKeyHandlerC1ERK7QStringibbP7QObject')
assert symbol['st_value'] == 0x1f7f9 and symbol['st_size'] == 1072
section = elf.get_section(symbol['st_shndx'])
delta = section['sh_offset'] - section['sh_addr']
decoder = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
changes = [(0x1f850, 'ldrb', 'r3, [r4, #0x14]', bytes.fromhex('1ce1')),
           (0x1fa88, 'beq.w', '#0x1f858', bytes.fromhex('aff30080'))]
patched = bytearray(original)
for address, mnemonic, operands, replacement in changes:
    offset = address + delta
    instruction = next(decoder.disasm(original[offset:offset+4], address))
    assert (instruction.mnemonic, instruction.op_str) == (mnemonic, operands)
    assert instruction.size == len(replacement)
    patched[offset:offset+len(replacement)] = replacement
    result = next(decoder.disasm(replacement, address))
    print(hex(address), mnemonic, operands, '->', result.mnemonic, result.op_str)
    assert (result.mnemonic, result.op_str) == (
        ('b', '#0x1fa8c') if address == 0x1f850 else ('nop.w', ''))
changed = {i for i, (a, b) in enumerate(zip(original, patched)) if a != b}
assert changed and changed <= {a + delta + i for a, _, _, r in changes for i in range(len(r))}
assert len(patched) == len(original)
target = ROOT / 'build/input-hotfix' / NAME
target.parent.mkdir(parents=True, exist_ok=True)
target.write_bytes(patched)
print('Original SHA256', hashlib.sha256(original).hexdigest())
print('Patched SHA256 ', hashlib.sha256(patched).hexdigest())
print('PASS only button-grab branches changed. Touch checks unchanged.')
