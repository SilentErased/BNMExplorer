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
reference=json.loads((docs/'api/reference.json').read_text(encoding='utf8'))
for section,groups in reference.items():
    for group in groups:
        assert group['intro']
        for item in group['items']:
            key=section+'/'+item['id']
            assert key in ids
            article=html.split('id="'+key+'"',1)[1].split('</article>',1)[0]
            assert 'class="snippet"' in article,key
            assert '—' not in item['d'] and '–' not in item['d'],key
assert 'Why missing?' not in html
