import re
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp'
with tempfile.TemporaryDirectory() as work:
    work = Path(work)
    fixture = work / 'fixture.c'
    shared = work / 'libil2cpp.so'
    binary = work / 'test'
    fixture.write_text('int dump_fixture_method(void) { return 73; }\n'
                       'const char padding[8192] = {1};\n')
    subprocess.run(['cc', '-shared', '-fPIC', '-Wl,-z,max-page-size=16384',
                    '-o', shared, fixture], check=True)
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                    '-I'+str(src/'Include'), '-I'+str(src/'explorer'),
                    '-o', binary, root/'tests/dump_layout.cpp', '-ldl'], check=True)
    rva, offset = map(int, subprocess.check_output([binary, shared], text=True).split())
    symbols = subprocess.check_output(['readelf', '-Ws', shared], text=True)
    symbol = int(re.search(r'^\s*\d+:\s+([0-9a-f]+).* dump_fixture_method$', symbols, re.M)[1], 16)
    phdrs = subprocess.check_output(['readelf', '-Wl', shared], text=True)
    loads = re.findall(r'^\s*LOAD\s+(0x\w+)\s+(0x\w+)\s+0x\w+\s+(0x\w+)\s+0x\w+\s+R E', phdrs, re.M)
    expected = [file_offset + symbol - vaddr for file_offset, vaddr, size in
                (tuple(int(x, 16) for x in line) for line in loads) if vaddr <= symbol < vaddr + size]
    assert rva == symbol and expected == [offset], (symbol, rva, offset, expected)
    print(f'Loaded ELF and readelf agree: RVA 0x{rva:X}, file offset 0x{offset:X}.')
