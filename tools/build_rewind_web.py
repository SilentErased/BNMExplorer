import argparse
import gzip
import hashlib
import json
import math
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
rewind = root / 'third_party/rewind'


def write_changed(path, data):
    if not path.is_file() or path.read_bytes() != data:
        temporary = path.with_suffix(path.suffix + '.tmp')
        temporary.write_bytes(data)
        os.replace(temporary, path)


def compress_asset(original, destination):
    compressed = gzip.compress(original, compresslevel=9, mtime=0)
    if os.getenv('BNM_ZOPFLI') != '1' or len(compressed) < 3000:
        return compressed
    import zopfli.gzip
    cache = destination / 'deflate'
    cache.mkdir(exist_ok=True)
    path = cache / hashlib.sha256(original).hexdigest()
    if not path.exists():
        write_changed(path, zopfli.gzip.compress(original, numiterations=3))
    candidate = path.read_bytes()
    if len(candidate) < len(compressed) and gzip.decompress(candidate) == original:
        return candidate
    return compressed


def pack_assets(webroot, destination, max_size_mb):
    destination.mkdir(parents=True, exist_ok=True)
    files = [p for p in sorted(webroot.rglob('*')) if p.is_file() and p.suffix.lower() not in {'.br', '.gz', '.pdb', '.map'}]
    if not (webroot / 'worker.js').is_file() or not (webroot / '_framework/dotnet.js').is_file():
        raise ValueError('Missing browser worker or .NET runtime')
    types = {'.js': 'text/javascript', '.mjs': 'text/javascript', '.json': 'application/json', '.wasm': 'application/wasm', '.dll': 'application/octet-stream', '.dat': 'application/octet-stream', '.txt': 'text/plain', '.html': 'text/html'}
    payload = bytearray()
    manifest = []
    for path in files:
        if path.is_symlink():
            raise ValueError('Unexpected symlink in WebAssembly publish output')
        relative = path.relative_to(webroot).as_posix()
        original = path.read_bytes()
        compressed = compress_asset(original, destination)
        encoded = len(compressed) < len(original)
        stored = compressed if encoded else original
        manifest.append((f'/rewind/{relative}', len(payload), len(stored), types.get(path.suffix.lower(), 'application/octet-stream'), encoded))
        payload.extend(stored)
    if not math.isfinite(max_size_mb) or not 0.001 <= max_size_mb <= 100000:
        raise ValueError('Choose a positive embedded Rewind size limit')
    if len(payload) >= int(max_size_mb * 1_000_000):
        raise ValueError(f'Embedded Rewind payload exceeds {max_size_mb:g} MB')
    header = '#pragma once\n#include <cstddef>\nextern "C" const char bnm_rewind_payload[];\nstruct rewind_asset_record { const char* path; std::size_t offset, size; const char* type; bool gzip; };\nstatic constexpr rewind_asset_record rewind_manifest[] = {\n'
    for path, offset, size, mime, encoded in manifest:
        header += f'    {{{json.dumps(path)}, {offset}, {size}, {json.dumps(mime)}, {str(encoded).lower()}}},\n'
    header += '};\n'
    assembly = '.section .rodata.bnm_rewind,"a",%progbits\n.balign 16\n.global bnm_rewind_payload\n.hidden bnm_rewind_payload\nbnm_rewind_payload:\n.incbin ' + json.dumps((destination / 'rewind_payload.bin').resolve().as_posix()) + '\n'
    write_changed(destination / 'rewind_payload.bin', payload)
    write_changed(destination / 'rewind_manifest.hpp', header.encode())
    write_changed(destination / 'rewind_payload.S', assembly.encode())
    print(f'Embedded Rewind: {len(manifest)} assets, {len(payload):,} bytes')
    return destination


def build_web(destination, max_size_mb=30):
    dotnet = shutil.which('dotnet')
    if not dotnet:
        raise ValueError('Install .NET 10 SDK and run dotnet workload install wasm-tools')
    destination = Path(destination).resolve()
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.bnm-rewind-web-', dir=destination.parent) as temp:
        publish = Path(temp) / 'publish'
        subprocess.run([dotnet, 'publish', str(rewind / 'src/Rewind.Web/Rewind.Web.csproj'), '-c', 'Release',
                        '-m:1', '-p:InvariantGlobalization=false', '-p:UseSharedCompilation=false', '--nologo', '-o', str(publish)], cwd=rewind, check=True)
        webroot = publish / 'wwwroot'
        return pack_assets(webroot, destination, max_size_mb)


def main():
    parser = argparse.ArgumentParser(description='Build and pack the embedded Rewind browser engine.')
    parser.add_argument('--destination', type=Path, required=True)
    parser.add_argument('--rewind_max_size_mb', type=float, default=30)
    parser.add_argument('--webroot', type=Path)
    args = parser.parse_args()
    try:
        if args.webroot:
            pack_assets(args.webroot, args.destination, args.rewind_max_size_mb)
        else:
            build_web(args.destination, args.rewind_max_size_mb)
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        parser.exit(1, f'{error}\n')


if __name__ == '__main__':
    main()
