# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                       ./size.py
#                Check release file sizes

import argparse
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

def check(name, size):
    print(f'{size:12,d}  {name}')

def archive_item(archive, name, data, mode):
    info = zipfile.ZipInfo(name)
    info.create_system = 3
    info.external_attr = (0o100000 | mode) << 16
    archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)

def package(dest, items, include_inventory=False):
    items = list(items)
    inventory = ''.join(name + '\n' for _, name in items).encode('utf-8')
    if include_inventory:
        check('unpacked source', sum(path.stat().st_size for path, _ in items) + len(inventory))
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.bnm-zip-', dir=dest.parent) as stage:
        archive_path = Path(stage) / dest.name
        with zipfile.ZipFile(archive_path, 'w') as archive:
            for path, name in items:
                mode = 0o755 if name.endswith('/gradlew') else 0o644
                archive_item(archive, name, path.read_bytes(), mode)
            if include_inventory:
                archive_item(archive, 'tools/source-files.txt', inventory, 0o644)
        check(dest.name, archive_path.stat().st_size)
        with zipfile.ZipFile(archive_path) as archive:
            if archive.testzip() is not None:
                raise ValueError('Damaged archive')
            if not include_inventory:
                for entry in archive.infolist():
                    check(entry.filename, entry.file_size)
        os.replace(archive_path, dest)

def release_items(library, with_rewind=False):
    items = [(library, 'arm64-v8a/libBNMExplorer.so'), (root / 'LICENSE', 'LICENSE'),
             (root / 'docs/assets/material-symbols-LICENSE.txt', 'LICENSE-Material-Symbols.txt')]
    if with_rewind:
        vendor = root / 'third_party/rewind'
        items.extend((vendor / name, 'licenses/rewind/' + name) for name in ('LICENSE', 'NOTICE', 'THIRD-PARTY-NOTICES.md', 'UPSTREAM'))
        items.extend((path, 'licenses/rewind/dependencies/' + path.name) for path in sorted((vendor / 'dependency_licenses').glob('*')) if path.is_file())
    return tuple(items)

def main():
    parser = argparse.ArgumentParser(description='Measure and package BNMExplorer release files.')
    parser.add_argument('--library', type=Path)
    parser.add_argument('--with_rewind', action='store_true')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--source', type=Path)
    parser.add_argument('--source_abi', choices=('arm64-v8a', 'all'), default='arm64-v8a')
    args = parser.parse_args()
    if args.library and not args.output:
        parser.error('Set --output to a package path')
    try:
        if args.source:
            package(args.source, source_items(args.source_abi), include_inventory=True)
        if args.library:
            check('stripped library', args.library.stat().st_size)
            package(args.output, release_items(args.library, args.with_rewind))
        if not args.source and not args.library:
            check('unpacked source', sum(path.stat().st_size for path, _ in source_items(args.source_abi)))
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'{error}\n')

if __name__ == '__main__':
    main()
