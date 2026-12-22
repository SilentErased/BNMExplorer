from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
cpp = root / "BNMExplorerDEBUG/app/src/main/cpp"
source = cpp / "explorer/lua_scene.hpp"
embed = cpp / "explorer/scene_tools.hpp"
lua = cpp / "lua"
start = 'R"BNMAPP('
tail = ')BNMAPP";'
assert embed.read_text().split(start, 1)[1].split(tail, 1)[0] == (root / "tools/scene_tools.lua").read_text()
with TemporaryDirectory() as work_path:
    work = Path(work_path)
    (work / "lua_scene_impl.hpp").write_text(source.read_text().replace('#include "lua_objects.hpp"\n', '').replace('#include "autodetect/variant_namespace.hpp"\n', ''))
    exe = work / "scene_fixture"
    run(["g++", "-std=c++20", "-Wno-register", "-O1", "-I", str(lua), "-I", str(work),
         str(root / "tests/lua_scene_fixture.cpp"), *(str(path) for path in sorted(lua.glob("*.c"))), "-o", str(exe)], check=True)
    run([str(exe)], check=True, cwd=root)
