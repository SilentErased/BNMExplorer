# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                       ./size.py
#                Check release file sizes

import argparse
import math
import os
import subprocess
import tempfile
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
manifest = root / 'tools/source-files.txt'
openssl_root = Path('BNMExplorerDEBUG/app/src/main/cpp/extern/OpenSSL')
ignored_dirs = {'dist', '.bnm-build', '.cxx', '.gradle', '.idea', '__pycache__', '.externalNativeBuild', 'build', 'CMakeFiles', '.git'}

def read_candidates():
    if (root / '.git').exists():
        tracked = subprocess.check_output(['git', 'ls-files', '-z'], cwd=root)
        return [Path(os.fsdecode(path)) for path in tracked.split(b'\0') if path]
    if manifest.is_file():
        return [Path(name) for name in manifest.read_text(encoding='utf-8').splitlines() if name]
    files = []
    for folder, dirs, names in os.walk(root):
        dirs[:] = [name for name in dirs if name not in ignored_dirs and not name.startswith('cmake-build-')]
        files.extend((Path(folder) / name).relative_to(root) for name in names)
    return files

def source_items(source_abi):
    for relative in sorted(set(read_candidates())):
        if relative == manifest.relative_to(root):
            continue
        if any(part in ignored_dirs or part.startswith('cmake-build-') for part in relative.parts[:-1]):
            continue
        if relative.name == 'local.properties' or relative.suffix in {'.iml', '.pyc', '.apk', '.aab'}:
            continue
        if relative.parts[0] == 'notes':
            continue
        if source_abi != 'all' and relative.is_relative_to(openssl_root):
            tail = relative.relative_to(openssl_root).parts
            if len(tail) > 1 and tail[0] != source_abi:
                continue
        path = root / relative
        if not path.resolve().is_relative_to(root) or not path.is_file() or path.is_symlink():
            raise ValueError(f'Missing or invalid source file {relative}. Extract the source ZIP into a new folder.')
        yield path, relative.as_posix()

def check(name, size, limit):
    print(f'{size:12,d}  {name}')
    if size >= limit:
        raise ValueError(f'{name} must be below {limit} bytes')

def archive_item(archive, name, data, mode):
    info = zipfile.ZipInfo(name)
    info.create_system = 3
    info.external_attr = (0o100000 | mode) << 16
    archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)

def package(dest, items, limit, include_inventory=False):
    items = list(items)
    inventory = ''.join(name + '\n' for _, name in items).encode('utf-8')
    if include_inventory:
        check('unpacked source', sum(path.stat().st_size for path, _ in items) + len(inventory), limit)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.bnm-zip-', dir=dest.parent) as stage:
        archive_path = Path(stage) / dest.name
        with zipfile.ZipFile(archive_path, 'w') as archive:
            for path, name in items:
                mode = 0o755 if name.endswith('/gradlew') else 0o644
                archive_item(archive, name, path.read_bytes(), mode)
            if include_inventory:
                archive_item(archive, 'tools/source-files.txt', inventory, 0o644)
        check(dest.name, archive_path.stat().st_size, limit)
        with zipfile.ZipFile(archive_path) as archive:
            if archive.testzip() is not None:
                raise ValueError('Damaged archive')
            if not include_inventory:
                for entry in archive.infolist():
                    check(entry.filename, entry.file_size, limit)
        os.replace(archive_path, dest)

def main():
    parser = argparse.ArgumentParser(description='Measure and package BNMExplorer release files.')
    parser.add_argument('--max_size_mb', type=float, default=44)
    parser.add_argument('--library', type=Path)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--source', type=Path)
    parser.add_argument('--source_abi', choices=('arm64-v8a', 'all'), default='arm64-v8a')
    args = parser.parse_args()
    if not math.isfinite(args.max_size_mb) or args.max_size_mb <= 0:
        parser.error('Choose a positive size limit')
    if args.library and not args.output:
        parser.error('Set --output to a package path')
    limit = int(args.max_size_mb * 1_000_000)
    try:
        if args.source:
            package(args.source, source_items(args.source_abi), limit, include_inventory=True)
        if args.library:
            check('stripped library', args.library.stat().st_size, limit)
            package(args.output, (
                (args.library, 'arm64-v8a/libBNMExplorer.so'),
                (root / 'LICENSE', 'LICENSE'),
                (root / 'docs/assets/material-symbols-LICENSE.txt', 'LICENSE-Material-Symbols.txt'),
            ), limit)
        if not args.source and not args.library:
            check('unpacked source', sum(path.stat().st_size for path, _ in source_items(args.source_abi)), limit)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'{error}\n')

if __name__ == '__main__':
    main()
