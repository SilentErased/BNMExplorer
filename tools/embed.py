import json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
folder=root/'BNMExplorerDEBUG/app/src/main/cpp/explorer'
def write_changed(path,data):
    if not path.is_file() or path.read_bytes()!=data:
        path.write_bytes(data)

capture=(root/'docs/examples/freecamera_h265.lua').read_text(encoding='utf8')
for name,source in [('mods','mods.lua'),('scene_tools','scene_tools.lua'),('signal_follow','signal_follow.lua.in')]:
    raw=(root/'tools'/source).read_text(encoding='utf8').replace('@capture',capture)
    assert ')BNMAPP"' not in raw
    write_changed(folder/(name+'.hpp'),('#pragma once\nstatic constexpr char '+name+'_lua[] = R"BNMAPP('+raw+')BNMAPP";\n').encode())
page=folder/'explorer_html.cpp'
s=page.read_text(encoding='utf8')
infer=(root/'extension/src/infer.js').read_text(encoding='utf8')
infer=infer[infer.index('/*infer:begin*/'):infer.index('/*infer:end*/')+len('/*infer:end*/')]
assert ')HTML"' not in infer
s=s[:s.index('/*infer:begin*/')]+infer+s[s.index('/*infer:end*/')+len('/*infer:end*/'):]
start=s.index('  const code=',s.index('async function signal_copy_lua_example()'))
end=s.index('\n',start)
write_changed(page,(s[:start]+'  const code='+json.dumps(capture)+';'+s[end:]).encode())
