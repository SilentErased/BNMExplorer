from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
source = (root / "BNMExplorerDEBUG/app/src/main/cpp/explorer/lua_objects.hpp").read_text()
with TemporaryDirectory() as directory:
    work = Path(directory)
    with (work / "members.hpp").open("w") as output:
        for start, end in [
            ("struct member_info {", "static Il2CppGCHandle new_handle"),
            ("static const std::vector<MethodInfo*>& find_candidates", "static std::string sig_normalize_token"),
            ("static std::span<const PropertyInfo> lua_properties", "static thread_local char g_last_native_exception"),
            ("static member_info find_lua_member", "static int l_ref_index")
        ]:
            output.write(source[source.index(start):source.index(end, source.index(start))])
    index = source[source.index("static int l_ref_index("):source.index("static int l_ref_tostring(")]
    index = index[:index.index("    if (lua_type")] + index[index.index("    auto* r ="):index.index("    if (strcmp(key,")] + index[index.index("    if (!r->klass)"):]
    (work / "index.hpp").write_text(index)
    lua = root / "BNMExplorerDEBUG/app/src/main/cpp/lua"
    run(["g++", "-std=c++20", "-Wno-register", "-I", directory, "-I", str(lua), *map(str,lua.glob("*.c")), str(root / "tests/lua_members.cpp"), "-o", str(work / "members")], check=True)
    run([work / "members"], cwd=work, check=True)
