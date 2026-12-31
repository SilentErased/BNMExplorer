from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp'
explorer = src / 'explorer'
hooks = (explorer / 'lua_hooks.hpp').read_text()
values = (explorer / 'lua_values.hpp').read_text()
objects = (explorer / 'lua_objects.hpp').read_text()


def section(source, first, last):
    start = source.index(first)
    return source[start:source.index(last, start)]


with tempfile.TemporaryDirectory() as work:
    folder = Path(work)
    (folder / 'values.inc').write_text(''.join([
        section(values, 'enum class value_kind', 'static void push_object'),
        section(values, 'static int absolute_index', '#include "lua_pointer'),
        section(values, 'static value_kind kind_from_name', 'static value_kind kind_from_type'),
        section(values, 'static size_t kind_size', 'static void append_utf8_codepoint'),
        section(values, 'static int kind_components', 'static int vec_arith'),
        section(values, 'static void lua_push_int64_exact', 'static void push_return'),
        section(objects, 'static std::string sig_normalize_token', 'static std::vector<std::string> sig_split')
    ]))
    (folder / 'hooks.inc').write_text(section(hooks, 'enum class lua_hook_struct_abi', '#ifdef BNM_APP_NAMESPACE_CLOSE'))
    executable = folder / 'hooks'
    compiler = shlex.split(os.environ.get("HOOK_CXX", "g++"))
    runner = shlex.split(os.environ.get("HOOK_RUNNER", ""))
    subprocess.run([*compiler, '-x', 'c++', '-std=c++20', '-O2', '-UNDEBUG', '-w', '-pthread', '-I'+str(folder), '-I'+str(explorer),
                    '-I'+str(src/'lua'), str(root/'tests/hooks.cpp'), str(explorer/'variant_callbacks.cpp'),
                    *map(str, (src/'lua').glob('*.c')), '-o', str(executable)], check=True)
    subprocess.run([*runner, executable, root / "docs/examples/hook_refs.lua", root / "tools/mods.lua", root / "docs/examples/mod_patches.lua"], check=True, cwd=folder, timeout=120 if runner else 30)
