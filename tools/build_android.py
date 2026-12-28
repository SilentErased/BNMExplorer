import argparse
import hashlib
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib
from pathlib import Path

root = Path(__file__).resolve().parents[1]
cpp = root / 'BNMExplorerDEBUG/app/src/main/cpp'

def call(*args, environment=None):
    subprocess.run([str(arg) for arg in args], cwd=root, env=environment, check=True)

def logical_cpus():
    try:
        return len(os.sched_getaffinity(0))
    except (AttributeError, OSError):
        return os.cpu_count() or 1

def installed_memory():
    try:
        if os.name == 'nt':
            import ctypes
            memory_kib = ctypes.c_ulonglong()
            if ctypes.windll.kernel32.GetPhysicallyInstalledSystemMemory(ctypes.byref(memory_kib)):
                return memory_kib.value * 1024
        if sys.platform == 'darwin':
            return int(subprocess.check_output(['sysctl', '-n', 'hw.memsize']))
        if sys.platform.startswith('linux'):
            kb = re.search(r'^MemTotal:\s+(\d+)', Path('/proc/meminfo').read_text(), re.M)
            limits = [int(kb[1]) * 1024] if kb else []
            for name in ('/sys/fs/cgroup/memory.max', '/sys/fs/cgroup/memory/memory.limit_in_bytes'):
                path = Path(name)
                if path.is_file():
                    value = path.read_text().strip()
                    if value.isdigit():
                        limits.append(int(value))
            if limits:
                return min(limits)
    except (AttributeError, OSError, ValueError, subprocess.CalledProcessError):
        pass
    return None

def build_parallelism(args):
    jobs = args.jobs or logical_cpus()
    memory = installed_memory()
    native_cap = max(1, (memory - (1536 << 20)) // (2 << 30)) if memory is not None else 2
    native_jobs = args.native_jobs or min(jobs, native_cap)
    lto_jobs = args.lto_jobs or min(jobs, max(1, native_cap * 2))
    return jobs, native_jobs, lto_jobs

def same_bytes(left, right):
    while True:
        chunk = left.read(1 << 20)
        if chunk != right.read(1 << 20):
            return False
        if not chunk:
            return True

def package_is_current(output_zip, items):
    try:
        with zipfile.ZipFile(output_zip) as archive:
            if archive.namelist() != [name for _, name in items]:
                return False
            for source, name in items:
                size = source.stat().st_size
                if archive.getinfo(name).file_size != size:
                    return False
                with source.open('rb') as expected, archive.open(name) as packaged:
                    if not same_bytes(expected, packaged):
                        return False
        return True
    except (OSError, EOFError, RuntimeError, NotImplementedError, zipfile.BadZipFile, zlib.error):
        return False

def default_build_dir(args, ndk):
    identifier = hashlib.sha256(os.fsencode(ndk)).hexdigest()[:10]
    return root / '.bnm-build' / f'{args.configuration.lower()}-{args.abi}-{args.size_profile}-{identifier}'

def sdk_path():
    for name in ('ANDROID_SDK_ROOT', 'ANDROID_HOME'):
        if os.environ.get(name):
            return Path(os.environ[name]).expanduser().resolve()
    if os.name == 'nt' and os.environ.get('LOCALAPPDATA'):
        return Path(os.environ['LOCALAPPDATA']) / 'Android/Sdk'
    return None

def find_ndk(explicit, sdk):
    if explicit:
        return explicit.expanduser().resolve()
    for name in ('ANDROID_NDK_HOME', 'ANDROID_NDK_ROOT'):
        if os.environ.get(name):
            return Path(os.environ[name]).expanduser().resolve()
    if sdk and (sdk / 'ndk').is_dir():
        candidates = [
            (tuple(map(int, path.name.split('.'))), path)
            for path in (sdk / 'ndk').iterdir()
            if re.fullmatch(r'\d+(?:\.\d+){1,3}', path.name)
            and (path / 'build/cmake/android.toolchain.cmake').is_file()
        ]
        if candidates:
            return max(candidates)[1]
    raise ValueError('Set ANDROID_NDK_HOME or pass --ndk to point to a complete Android NDK.')

def find_tool(name, sdk, cmake_version):
    binary_name = name + ('.exe' if os.name == 'nt' else '')
    if sdk:
        candidate = sdk / 'cmake' / cmake_version / 'bin' / binary_name
        if candidate.is_file():
            return candidate
    path = shutil.which(binary_name)
    if path:
        return path
    raise ValueError(f'Install {name} and add it to PATH, or use Android SDK CMake {cmake_version}.')

def select_variants(value):
    rows = (cpp / 'Include/autodetect/unity_variants.inc').read_text().splitlines()
    rules = [row.removeprefix('bnm_variant(').removesuffix(')').split(',') for row in rows]
    if value == 'all':
        return 'all'
    selected = []
    for requested in value.split(','):
        requested = requested.strip()
        version = re.fullmatch(r'(\d+)\.(\d+)\.(\d+)(?:[abfp]\d+)?', requested)
        match = None
        for name, _, _, major, low, high, first, _ in rules:
            if name == requested or (version and int(version[1]) == int(major) and
                    int(low) <= int(version[2]) <= int(high) and int(version[3]) >= int(first)):
                match = name
        if not match:
            raise ValueError(f'Unsupported Unity version or adapter: {requested}')
        if match not in selected:
            selected.append(match)
    return ','.join(selected)


def compile_android(args):
    variants = select_variants(args.unity_version)
    suffix = '' if variants == 'all' else '-' + variants.replace(',', '-')
    print(f'Unity adapters: {variants}', flush=True)
    started_at = time.perf_counter()
    gradle = (root / 'BNMExplorerDEBUG/app/build.gradle').read_text(encoding='utf-8')
    cmake_version = re.search(r"cmake\s*\{[^}]*version\s+'([^']+)'", gradle)
    android_api = re.search(r'minSdk\s+(\d+)', gradle)
    if not cmake_version or not android_api:
        raise ValueError('Cannot read CMake version and minSdk from app/build.gradle.')
    sdk = sdk_path()
    ndk = find_ndk(args.ndk, sdk)
    cmake = find_tool('cmake', sdk, cmake_version[1])
    ninja = find_tool('ninja', sdk, cmake_version[1])
    host = {'Windows': 'windows-x86_64', 'Linux': 'linux-x86_64', 'Darwin': 'darwin-x86_64'}.get(platform.system())
    if not host:
        raise ValueError('Unsupported Android NDK host platform.')
    strip = ndk / 'toolchains/llvm/prebuilt' / host / 'bin' / ('llvm-strip.exe' if os.name == 'nt' else 'llvm-strip')
    toolchain = ndk / 'build/cmake/android.toolchain.cmake'
    openssl = cpp / 'extern/OpenSSL' / args.abi
    for path in (toolchain, strip, openssl / 'include/openssl/ssl.h', openssl / 'lib/libssl.a', openssl / 'lib/libcrypto.a'):
        if not path.is_file():
            raise ValueError(f'Missing build input: {path}')
    build_dir = args.build_dir or Path(str(default_build_dir(args, ndk)) + suffix)
    if args.output_folder == build_dir:
        raise ValueError('The artifact directory must differ from the build directory.')
    build_started_at = time.perf_counter()
    jobs, native_jobs, lto_jobs = build_parallelism(args)
    environment = os.environ.copy()
    launcher = shutil.which('ccache') or ''
    if launcher:
        environment.setdefault('CCACHE_DIR', str(root / '.bnm-build' / 'ccache'))
        environment.setdefault('CCACHE_BASEDIR', str(root))
    rewind_assets = ''
    if args.with_rewind:
        from build_rewind_web import build_web
        rewind_assets = str(build_web(build_dir / 'rewind_assets', args.rewind_max_size_mb))
    print(f'Build: {build_dir} | Ninja jobs: {jobs} | native jobs: {native_jobs} | LTO jobs: {lto_jobs} | ccache: {"yes" if launcher else "no"}', flush=True)
    call(sys.executable, '-B', root / 'tools/embed.py')
    call(sys.executable, '-B', root / 'tools/docs.py')
    call(cmake, '-S', cpp, '-B', build_dir, '-G', 'Ninja', f'-DCMAKE_MAKE_PROGRAM={ninja}',
         f'-DCMAKE_TOOLCHAIN_FILE={toolchain}', f'-DANDROID_PLATFORM=android-{android_api[1]}',
         f'-DANDROID_ABI={args.abi}', '-DANDROID_STL=c++_static', f'-DCMAKE_BUILD_TYPE={args.configuration}',
         '-Dbnm_compact_release=' + ('ON' if args.size_profile == 'compact' else 'OFF'),
         f'-Dbnm_rewind_assets={rewind_assets}',
         f'-Dpage_python={sys.executable}', f'-Dbnm_variants={variants}', f'-Dbnm_native_jobs={native_jobs}', f'-Dbnm_lto_jobs={lto_jobs}',
         f'-DCMAKE_C_COMPILER_LAUNCHER={launcher}', f'-DCMAKE_CXX_COMPILER_LAUNCHER={launcher}',
         environment=environment)
    call(cmake, '--build', build_dir, '--target', 'BNMExplorer', '--parallel', jobs, environment=environment)
    print(f'Configure and compile: {time.perf_counter() - build_started_at:.2f} s', flush=True)

    args.output_folder.mkdir(parents=True, exist_ok=True)
    name = f'BNMExplorer-{args.configuration}-{args.abi}{suffix}' + ('-Rewind.zip' if args.with_rewind else '.zip')
    output_zip = args.output_folder / name
    with tempfile.TemporaryDirectory(prefix='.bnm-stage-', dir=args.output_folder) as stage_name:
        stage = Path(stage_name)
        library = stage / 'libBNMExplorer.so'
        shutil.copyfile(build_dir / library.name, library)
        call(strip, '--strip-unneeded', library)
        from size import release_items
        items = release_items(library, args.with_rewind)
        if package_is_current(output_zip, items):
            print(f'Unchanged package: {output_zip.name} ({output_zip.stat().st_size:,} bytes)')
        else:
            staged_zip = stage / name
            package_args = ['--with_rewind'] if args.with_rewind else []
            call(sys.executable, '-B', root / 'tools/size.py',
                 '--library', library, '--output', staged_zip, *package_args)
            os.replace(staged_zip, output_zip)
        raw_output = args.output_folder / ('libBNMExplorer' + suffix + ('-Rewind.so' if args.with_rewind else '.so'))
        os.replace(library, raw_output)
    print(f'Stripped ARM64 library: {raw_output.stat().st_size:,} bytes')
    print(f'Total: {time.perf_counter() - started_at:.2f} s')


def main():
    parser = argparse.ArgumentParser(description='Build and package the Android ARM64 release.')
    parser.add_argument('--configuration', choices=('Release', 'Debug'), default='Release')
    parser.add_argument('--abi', choices=('arm64-v8a',), default='arm64-v8a')
    parser.add_argument('--output_folder', type=Path, default=root / 'dist')
    parser.add_argument('--build_dir', type=Path)
    parser.add_argument('--ndk', type=Path)
    parser.add_argument('--jobs', type=int, default=0)
    parser.add_argument('--size_profile', choices=('compact', 'balanced'), default='compact')
    parser.add_argument('--native_jobs', type=int, default=0)
    parser.add_argument('--lto_jobs', type=int, default=0)
    parser.add_argument('--unity_version', default='all', help='Unity version, adapter, comma-separated list or all')
    parser.add_argument('--with_rewind', action='store_true', default=True)
    parser.add_argument('--without_rewind', dest='with_rewind', action='store_false')
    parser.add_argument('--rewind_max_size_mb', type=float, default=30)
    args = parser.parse_args()
    for name in ('jobs', 'native_jobs', 'lto_jobs'):
        if not 0 <= getattr(args, name) <= 1024:
            parser.error(f'--{name} must be zero (automatic) or 1 through 1024')
    if not 0.001 <= args.rewind_max_size_mb <= 100000:
        parser.error('--rewind_max_size_mb must be between 0.001 and 100000')
    args.output_folder = args.output_folder.expanduser().resolve()
    if args.build_dir:
        args.build_dir = args.build_dir.expanduser().resolve()
        if args.build_dir == root or args.build_dir.is_relative_to(cpp):
            parser.error('--build_dir must be separate from the source directory')
    try:
        compile_android(args)
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'{error}\n')

if __name__ == '__main__':
    main()
