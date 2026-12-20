import json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
folder=root/'BNMExplorerDEBUG/app/src/main/cpp/explorer'
capture=(root/'docs/examples/freecamera_h265.lua').read_text(encoding='utf8')
for name,source in [('scene_tools','scene_tools.lua'),('signal_follow','signal_follow.lua.in')]:
    raw=(root/'tools'/source).read_text(encoding='utf8').replace('@capture',capture)
    assert ')BNMAPP"' not in raw
    (folder/(name+'.hpp')).write_bytes(('#pragma once\nstatic constexpr char '+name+'_lua[] = R"BNMAPP('+raw+')BNMAPP";\n').encode())
page=folder/'explorer_html.cpp'
s=page.read_text(encoding='utf8')
start=s.index('  const code=',s.index('async function signal_copy_lua_example()'))
end=s.index('\n',start)
page.write_bytes((s[:start]+'  const code='+json.dumps(capture)+';'+s[end:]).encode())
