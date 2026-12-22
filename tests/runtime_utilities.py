from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp'
runtime = (src / 'explorer/lua_runtime.hpp').read_text()
stdlib = (src / 'explorer/lua_stdlib.hpp').read_text()
delays = runtime[runtime.index('static int l_every'):runtime.index('static int l_on_update')]
utilities = stdlib[stdlib.index('static int64_t l_bit_operand'):stdlib.index('static int l_mem_read_int')]
fixture = r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <lua.h>
#include <lualib.h>
#include <lauxlib.h>
static int add_task(lua_State* state, double delay, double interval, bool repeating) {
    assert(lua_isfunction(state, 1));
    lua_pushnumber(state, delay);
    lua_pushnumber(state, interval);
    lua_pushboolean(state, repeating);
    return 3;
}
''' + delays + utilities + r'''
int main() {
    auto* state = luaL_newstate();
    luaL_openlibs(state);
    const struct { const char* name; lua_CFunction method; } functions[] = {
        {"every", l_every}, {"after", l_after}, {"lshift", l_bit_lshift}, {"rshift", l_bit_rshift},
        {"arshift", l_bit_arshift}, {"band", l_bit_band}, {"bor", l_bit_bor}, {"bxor", l_bit_bxor},
        {"bnot", l_bit_bnot}, {"decode", l_b64_decode_fn}, {"encode", l_b64_encode_fn}
    };
    for (auto function : functions) {
        lua_pushcfunction(state, function.method);
        lua_setglobal(state, function.name);
    }
    const char* script = R"LUA(
        local function noop() end
        local d, i, r = every(0.125, noop)
        assert(d == 0.125 and i == 0.125 and r)
        d, i, r = after(-1, noop)
        assert(d == 0 and i == 0 and not r)
        assert(not pcall(every, 0/0, noop))
        assert(not pcall(after, math.huge, noop))
        assert(lshift(2, 4) == 32 and rshift(32, 4) == 2 and arshift(-8, 2) == -2)
        assert(lshift(7, 64) == 0 and rshift(-1, 200) == 0 and arshift(-8, 64) == -1)
        for _, name in ipairs({lshift, rshift, arshift}) do
            assert(not pcall(name, 7, -1))
            assert(not pcall(name, 7, 1.5))
            assert(not pcall(name, 7, math.huge))
            assert(not pcall(name, 0/0, 3))
        end
        assert(band(3, 5) == 1 and bor(3, 5) == 7 and bxor(3, 5) == 6 and bnot(5) == -6)
        assert(not pcall(band, 2^63))
        assert(decode("aGVs\r\nbG8=") == "hello")
        assert(encode("hello") == "aGVsbG8=")
    )LUA";
    int status = luaL_dostring(state, script);
    if (status) fprintf(stderr, "%s\n", lua_tostring(state, -1));
    lua_close(state);
    return status;
}
'''
with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp)
    test = temp / 'check.cpp'
    executable = temp / 'check'
    test.write_text(fixture)
    subprocess.run(['g++', '-w', '-std=c++20', '-fsanitize=undefined', '-I' + str(src / 'lua'),
                    str(test), *map(str, sorted((src / 'lua').glob('*.c'))), '-o', str(executable)], check=True)
    subprocess.run([executable], check=True)

print('runtime utilities fixture passed')
