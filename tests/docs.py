# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                       ./docs.py
#       Check generated reference links and topics

from pathlib import Path
import json,re
root=Path(__file__).resolve().parents[1]
docs=root/'docs'
html=(docs/'index.html').read_text(encoding='utf8')
index=(docs/'llms.txt').read_text(encoding='utf8')
assert len(index.encode())<4096
ids=re.findall(r' id="([^"]+)"',html)
assert len(ids)==len(set(ids))
for link in re.findall(r'href="#([^"]+)"',html):
    assert link in ids,link
for item in json.loads((docs/'assets/search.json').read_text(encoding='utf8')):
    assert item[0] in ids
for link in re.findall(r'/BNMExplorer/(api/[^)]+)',index):
    assert (docs/link).read_bytes() in (docs/'llms-full.txt').read_bytes()
    assert (docs/link).read_bytes() in (root/'BNMExplorerDEBUG/app/src/main/cpp/explorer/lua_docs.cpp').read_bytes()
print(len(ids),'unique HTML ids')
