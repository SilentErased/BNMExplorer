# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                       ./docs.py
#         Build or navigate the LuaBNM reference

import json,re
from html import escape as esc
from pathlib import Path
from headers import banner

root=Path(__file__).resolve().parents[1]
docs=root/'docs'
base='https://silenterased.github.io/BNMExplorer/'
data=json.loads((docs/'api/reference.json').read_text(encoding='utf8'))
def save(path,text):
    content = text.encode('utf8')
    if not path.is_file() or path.read_bytes() != content:
        path.write_bytes(content)
def inline(text):
    return re.sub(r'{{(.*?)}}',r'<code>\1</code>',esc(text))
def sample(code):
    pattern=r'("--.*?"|"(?:[^"\\]|\\.)*"|--[^\n]*|\b(?:and|then|else|if|do|end|local|return|function|for|in|true|false|nil|or|not|while)\b|\b\d+\b)'
    chunks=re.split(pattern,code)
    for n,chunk in enumerate(chunks):
        value=esc(chunk)
        if n%2:
            tag='s' if chunk.startswith(('"','--')) else 'b'
            value=f'<{tag}>{value}</{tag}>'
        chunks[n]=value
    return '<div class="snippet"><button data-copy>Copy</button><pre><code>'+''.join(chunks)+'</code></pre></div>'

topic_index='# LuaBNM\n\nUse lua_api_docs with a topic id or read the Markdown below.\n\n'
source=root/'BNMExplorerDEBUG/app/src/main/cpp/explorer/lua_docs.cpp'
native=banner(source,'Inline MCP help generated from reference.json')+'#include "lua_docs.hpp"\n\nconst char* lua_topic(const std::string& topic) {\n'
pages=[]
nav=[]
search=[]
full=[]
def embed(keys,text):
    assert ')BNM"' not in text
    expr=' || '.join('topic == "'+key+'"' for key in dict.fromkeys(keys))
    return '    if ('+expr+') return R"BNM('+text+')BNM";\n'
for section,groups in data.items():
    nav.append('<section data-tab="'+section+'">')
    links=[(section+'/'+i['id'],esc(i['t'])) for group in groups for i in group['items']]
    for group in groups:
        topic=group['topic']
        title=group['g']
        md='# '+title+'\n\n'
        topic_index+=f'- [{topic}]({base}api/{topic}.md) — {title}\n'
        nav.append('<details open><summary>'+esc(title)+'</summary>')
        for item in group['items']:
            key=section+'/'+item['id']
            t=esc(item['t'])
            sig=item['sig']
            search.append([key,item['t'],sig,title])
            nav.append(f'<a href="#{key}">{t}</a>')
            article=f'<article hidden id="{key}"><small>{esc(title)}</small><h1>{t}</h1><pre class="sig">{esc(sig)}</pre>'
            md+='## '+item['t']+'\n\n~~~text\n'+sig+'\n~~~\n\n'
            for paragraph in item['d'].split('\n'):
                if not paragraph: continue
                article+='<p>'+inline(paragraph)+'</p>'
                md+=re.sub(r'{{(.*?)}}',r'`\1`',paragraph)+'\n\n'
            if item.get('rows'):
                head=item.get('head') or ['Name','Type','Meaning']
                article+='<div class="table"><table>'
                for row in [head]+item['rows']:
                    cell='th' if row==head else 'td'
                    article+='<tr>'+''.join(f'<{cell}>{inline(val)}</{cell}>' for val in row)+'</tr>'
                    md+=' | '.join(v.replace('|','\\|') for v in row)+'\n'
                    if row==head: md+=' | '.join(['---']*len(row))+'\n'
                article+='</table></div>'
                md+='\n'
            if item.get('errors'):
                article+='<p class="error"><strong>On failure</strong> '+inline(item['errors'])+'</p>'
                md+='**On failure** '+item['errors']+'\n\n'
            if item.get('src'):
                path=item['src']
                assert (docs/path).is_file()
                article+=f'<a href="{path}" download>Download {path}</a>'
                md+=f'[Download {path}]({base}{path})\n\n'
            for heading,code,*extra in [('Example',item.get('code'))]+(item.get('more') or []):
                if extra:
                    article+="<p>"+inline(extra[0])+"</p>"
                    md+=extra[0]+"\n\n"
                if not code: continue
                article+='<h2>'+esc(heading)+'</h2>'
                md+='### '+heading+'\n\n'
                if heading=='Limits':
                    article+='<p>'+inline(code)+'</p>'
                    md+=code+'\n\n'
                else:
                    article+=sample(code)
                    md+='~~~'+('json' if item['id']=='mcp' else 'lua')+'\n'+code+'\n~~~\n\n'
            n=links.index((key,t))
            prev,nxt=links[n-1],links[(n+1)%len(links)]
            article+=f'<footer><a href="#{prev[0]}">← {prev[1]}</a><a href="#{nxt[0]}">{nxt[1]} →</a></footer></article>'
            pages.append(article)
        nav.append('</details>')
        save(docs/f'api/{topic}.md',md)
        native+=embed([topic]+[i['id'] for i in group['items']],md)
        full.append(md)
    nav.append('</section>')
topic_index+=f'\n[All topics]({base}llms-full.txt)\n'
web_index=topic_index+f'''
Also there is readytouse projects inside
{base}readytouse/LivCamera.zip - livcamera ported from c#
{base}readytouse/S1lentsClientTemplate.zip - working mod menu using builtinresources
{base}readytouse/SilentsClientTMPRO.zip - working mod menu using textmesh pro
{base}readytouse/ZenithMenu.zip - Most beauty mod menu (use this if you will make mod menus for games) with sounds, corners and etc

READ THIS SKILL IF YOU WILL GENERATE ANY 3D PROPS
{base}unityllm.txt
'''
save(docs/'llms.txt',web_index)
save(docs/'llms-full.txt',web_index+'\n'+'\n'.join(full))
save(source,native+embed(['','index'],topic_index)+'    return nullptr;\n}\n')
assert len(search)==len({r[0] for r in search})
save(docs/'assets/search.json',json.dumps(search,ensure_ascii=False))
template=(root/'tools/index.html').read_text(encoding='utf8')
save(docs/'index.html',template.replace('@nav',''.join(nav)).replace('@pages','\n'.join(pages)).replace('@sample',sample('local camera = find_class("UnityEngine.Camera")\nlocal current = camera.main\nif is_valid(current) then\n  print(current.name, current.fieldOfView)\nend')))
print(len(search),'pages generated')
