from html.parser import HTMLParser
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import ctypes
import argparse
import json
import subprocess

root = Path(__file__).resolve().parents[1]
docs = root / 'docs'
src = root / 'BNMExplorerDEBUG/app/src/main/cpp/lua'
cli = argparse.ArgumentParser()
cli.add_argument('--inventory', type=Path)
options = cli.parse_args()


class Snippets(HTMLParser):
    def __init__(self):
        super().__init__()
        self.key, self.snippet, self.parts, self.cases = '', False, None, []

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == 'article':
            self.key = attrs['id']
        if tag == 'div' and attrs.get('class') == 'snippet':
            self.snippet = True
        if tag == 'code' and self.snippet:
            self.parts = []

    def handle_endtag(self, tag):
        if tag == 'code' and self.parts is not None:
            self.cases.append((self.key, ''.join(self.parts).encode()))
            self.parts, self.snippet = None, False

    def handle_data(self, data):
        if self.parts is not None:
            self.parts.append(data)


parser = Snippets()
parser.feed((docs / 'index.html').read_text(encoding='utf-8'))
inline = [(k, v) for k, v in parser.cases if k != 'guide/mcp']
for key, value in parser.cases:
    if key == 'guide/mcp':
        json.loads(value)
assert inline
files = [(str(p.relative_to(docs)), p.read_bytes()) for p in sorted(docs.rglob('*.lua'))]
archive_cases = []
for archive in sorted((docs / 'readytouse').glob('*.zip')):
    with ZipFile(archive) as zip_file:
        for entry in zip_file.infolist():
            if entry.filename.lower().endswith('.lua'):
                archive_cases.append((archive.name + '/' + entry.filename, zip_file.read(entry)))

with TemporaryDirectory() as work:
    shared = Path(work) / 'lua.so'
    subprocess.run(['g++', '-std=c++20', '-shared', '-fPIC', '-O1', '-Wl,-Bsymbolic', '-o', str(shared),
                    *map(str, sorted(src.glob('*.c')))], check=True)
    lua = ctypes.CDLL(str(shared))
    lua.luaL_newstate.restype = ctypes.c_void_p
    lua.lua_close.argtypes = [ctypes.c_void_p]
    lua.lua_settop.argtypes = [ctypes.c_void_p, ctypes.c_int]
    lua.luaL_loadbuffer.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p]
    lua.lua_tolstring.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p]
    lua.lua_tolstring.restype = ctypes.c_char_p
    lua.luaL_openlibs.argtypes = [ctypes.c_void_p]
    lua.lua_pcall.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int]
    state = lua.luaL_newstate()
    assert state
    lua.luaL_openlibs(state)

    def load(name, body):
        lua.lua_settop(state, 0)
        body = body.removeprefix(b'\xef\xbb\xbf')
        assert lua.luaL_loadbuffer(state, body, len(body), name.encode()) == 0, (name, lua.lua_tolstring(state, -1, None))

    def run(name, body):
        load(name, body)
        assert lua.lua_pcall(state, 0, 0, 0) == 0, (name, lua.lua_tolstring(state, -1, None))

    try:
        for name, body in inline + files + archive_cases:
            load(name, body)
        examples = dict(inline)
        run('scheduler fixture', b'''assert(_VERSION == 'Lua 5.1')
local tick, cancelled
function every(t, fn) tick = fn; return 73 end
function on_update(fn) return 74 end
function after(t, fn) return 75 end
function cancel(id) assert(id == 73); cancelled = true end
function print(...) end
''' + examples['ref/on_update'] + b'\nfor _ = 1, 5 do tick() end\nassert(cancelled)')
        for mode, expected in ((b'missing', b'0'), (b'unavailable', b'0'), (b'healthy', b'1')):
            prefix = b'local mode = "' + mode + b'"\n'
            run('audio fixture', prefix + b'''local scheduled = 0
local clip, handle = {}, {}
function on_game_start(fn) fn() end
function print(...) end
function after(t, fn) scheduled = scheduled + 1; fn() end
audio = {
  load = function() if mode == 'missing' then return nil, 'not found' end return clip end,
  play = function(c) assert(c == clip); if mode == 'unavailable' then return nil, 'no source' end return handle end,
  stop = function(h) assert(h == handle); return true end
}
''' + examples['ref/audio_play'] + b'\nassert(scheduled == ' + expected + b')')
        run('self-cancelling guard fixture', b'''local tick, cancelled
function every(t, fn) tick = fn; return 73 end
function cancel(id) assert(id == 73); cancelled = true end
function get_time() return 3 end
function find_objects_of_type() error('mock scene unavailable') end
function print(...) end
''' + examples['guide/crashes'] + b'\ntick()\nassert(cancelled)')
        def lua_literal(body):
            equals = b'='
            while b']' + equals + b']' in body:
                equals += b'='
            return b'[' + equals + b'[' + body + b']' + equals + b']'

        args = [lua_literal((root / p).read_bytes()) for p in
                ('docs/examples/freecamera_h265.lua', 'tools/signal_follow.lua.in')]
        run('Signal pacing mock', b'local function fixture(...)\n' +
            (root / 'tests/signal_pacing_mock.lua').read_bytes() +
            b'\nend\nfixture(' + b', '.join(args) + b')')

    finally:
        lua.lua_close(state)
mocked = {'ref/on_update', 'ref/audio_play', 'guide/crashes', 'examples/freecamera_h265.lua'}
if options.inventory:
    rows = [('HTML', name, 'Lua 5.1.5: синтаксис') for name, _ in inline]
    rows.extend(('Файл', name, 'Lua 5.1.5: синтаксис') for name, _ in files)
    rows.extend(('ZIP', name, 'Lua 5.1.5: синтаксис') for name, _ in archive_cases)
    rows.append(('HTML', 'guide/mcp', 'JSON: разобран'))
    heading = ('# Примеры документации: инвентарь проверок\n\n'
               'Каждый Lua-фрагмент загружен компилятором встроенного Lua 5.1.5 без исполнения. '
               '«Мок» означает дополнительный ограниченный тест поведения. Android IL2CPP не запускался.\n\n'
               '| Источник | Имя | Проверка |\n|---|---|---|\n')
    body = ''.join(f'| {kind} | `{name}` | {result}'
                   + (' + мок' if name in mocked else '') + ' |\n' for kind, name, result in rows)
    options.inventory.write_text(heading + body, encoding='utf-8')
print(len(inline), 'HTML Lua snippets;', len(files), 'Lua files;', len(archive_cases), 'Lua ZIP members; scheduler and audio fixtures passed')
