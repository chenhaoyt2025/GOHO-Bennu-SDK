#!/usr/bin/env bash
set -euo pipefail

S="$(cd "$(dirname "$0")/.." && pwd -P)"
T=${GOHO_TOOLCHAIN_PATH:-/Library/DaisyToolchain/0.2.0/arm}
A="$T/bin/arm-none-eabi"
D="$(mktemp -d "${TMPDIR:-/tmp}/goho-h743-static-init.XXXXXX")"
flags=(-mcpu=cortex-m7 -mthumb -mfloat-abi=hard -mfpu=fpv5-d16)
vendor="$S/third_party"
startup="$vendor/st/CM3_h7xx/startup/gcc/startup_stm32h743xx.s"
ld="$vendor/mutable_instruments/stmlib/linker_scripts/stm32h7xx_flash_application_large.ld"
"$A-g++" "${flags[@]}" -g -O2 -std=gnu++11 -fno-exceptions -fno-rtti \
  -ffunction-sections -fdata-sections -fshort-enums -I"$S" \
  -c "$S/tests/h743_static_init.cc" -o "$D/fixture.o"
"$A-gcc" "${flags[@]}" -c "$startup" -o "$D/startup.o"
"$A-gcc" "${flags[@]}" --specs=nosys.specs -T"$ld" \
  -Wl,--gc-sections,-Map,"$D/fixture.map" "$D/fixture.o" "$D/startup.o" \
  -o "$D/fixture.elf"
"$A-objcopy" --dump-section ".data=$D/data.bin" --dump-section ".text=$D/text.bin" \
  "$D/fixture.elf" "$D/fixture-inspection.elf"
"${PYTHON3:-python3}" - "$A-objdump" "$D" <<'PY'
from pathlib import Path
import re
import struct
import subprocess
import sys

objdump, out = sys.argv[1:]
out = Path(out)

def dump(*args):
    return subprocess.check_output([objdump, *args], text=True)

obj_sections = dump('-h', str(out / 'fixture.o'))
assert not re.search(r'\s\.init_array(?:\s|\.)', obj_sections), \
    'Fixture unexpectedly has a dynamic initializer'
elf = str(out / 'fixture.elf')
sections = dump('-h', elf)
symbols = dump('-t', '-C', elf)
found = {
    name: tuple(map(lambda x: int(x, 16), (size, vma, lma)))
    for name, size, vma, lma in re.findall(
        r'^\s*\d+\s+(\.\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)',
        sections, re.MULTILINE)
}
data_size, data_vma, data_lma = found['.data']
_, text_vma, _ = found['.text']
assert data_size > 0 and 0x20000000 <= data_vma < 0x20020000
assert 0x08020000 <= data_lma < 0x08200000
data = (out / 'data.bin').read_bytes()
text = (out / 'text.bin').read_bytes()

def address(symbol, section):
    pattern = (r'^([0-9a-f]+)\s+[^\n]*' + re.escape(section)
               + r'\s+[0-9a-f]+\s+(?:\(anonymous namespace\)::)?'
               + re.escape(symbol) + r'$')
    m = re.search(pattern, symbols, re.MULTILINE)
    assert m, f'{symbol} does not live in {section}'
    return int(m[1], 16)

assert address('_sidata', '*ABS*') == data_lma
assert address('_sdata', '.data') == data_vma
engine = address('engines', '.data') - data_vma
midi = address('midi', '.data') - data_vma
indicator = address('indicator', '.data') - data_vma
address('filter', '.data')
table, = struct.unpack_from('<I', data, engine)
count = data[engine + 4]
index, = struct.unpack_from('<I', data, engine + 8)
assert (count, index) == (3, 1), (count, index)
assert data[midi] == 6, f'wrong initial MIDI channel byte: {data[midi]}'
assert data[indicator] == 255, 'missing RGB indicator startup sentinel'
assert table == address('kNames', '.text')
pointers = struct.unpack_from('<III', text, table - text_vma)
names = [text[p - text_vma:].split(b'\0', 1)[0].decode() for p in pointers]
assert names == ['Kick + Snare', 'LFO + Envelope', 'Tap LFO'], names
print(f'H743 startup data: 3 names, index {index} ({names[index]}), MIDI channel 7')
print('H743 startup data: MIDI, engine, RGB and DJ state initialized; no fixture .init_array')
print(f'Linked fixture: {elf}')
PY
