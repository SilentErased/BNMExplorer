import gzip
import importlib.util
import re
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('build_rewind_web', root / 'tools/build_rewind_web.py')
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
with tempfile.TemporaryDirectory() as name:
    stage = Path(name)
    web = stage / 'web'
    (web / '_framework').mkdir(parents=True)
    files = {'worker.js': b'export {};' * 100, '_framework/dotnet.js': b'// test only', '_framework/a.wasm': b'\x00asm' * 100}
    for key, data in files.items():
        (web / key).write_bytes(data)
    dest = stage / 'bundle'
    module.pack_assets(web, dest, 1)
    payload = (dest / 'rewind_payload.bin').read_bytes()
    manifest = (dest / 'rewind_manifest.hpp').read_text()
    for path, offset, size, mime, compressed in re.findall(r'\{"/rewind/([^\"]+)", (\d+), (\d+), "([^\"]+)", (true|false)\}', manifest):
        stored = payload[int(offset):int(offset)+int(size)]
        assert (gzip.decompress(stored) if compressed == 'true' else stored) == files.pop(path)
        if path.endswith('.wasm'): assert mime == 'application/wasm'
    assert not files
    try:
        module.pack_assets(web, stage / 'too-large', 0.000001)
    except ValueError:
        pass
    else:
        raise AssertionError('limit should fail')
print('Rewind asset pack checks passed')
