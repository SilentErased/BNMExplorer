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
            tag='em' if chunk.startswith('--') else 's' if chunk.startswith(('"','--')) else 'b'
            value=f'<{tag}>{value}</{tag}>'
        chunks[n]=value
    return '<div class="snippet"><button data-copy>Copy</button><pre><code>'+''.join(chunks)+'</code></pre></div>'

topic_index=(root/'tools/llms_intro.md').read_text(encoding='utf8').rstrip()+'\n\n# LuaBNM\n\nUse lua_api_docs with a topic id or read the Markdown below.\n\n'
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
views=json.loads((root/'tools/views.json').read_text(encoding='utf8'))
explorer=source.with_name('explorer_html.cpp')
html=explorer.read_text(encoding='utf8')
start=html.index('const view_book=')
end=html.index('\n',start)
view_json=json.dumps(views,ensure_ascii=False,separators=(',',':'))
save(explorer,html[:start]+'const view_book='+view_json+';'+html[end:])
guide=['# Explorer windows','Open Windows or press Ctrl+K to find a view. Press F1 or select Help to see instructions for the current view. The arrow in the bottom bar switches to the previous view.']
nav.append('<section data-tab="workspace">')
for category in dict.fromkeys(view[1] for view in views.values()):
    nav.append('<details open><summary>'+esc(category)+'</summary>')
    for slug,(title,group,task,first,second,tip,related) in views.items():
        if category!=group: continue
        key='workspace/'+slug
        nav.append(f'<a href="#{key}">{esc(title)}</a>')
        search.append([key,title,task,'Workspace',first,second,tip])
        page=f'<article hidden id="{key}"><small>Workspace / {esc(group)}</small><h1>{esc(title)}</h1><p>{esc(task)}.</p>'
        page+='<h2>Start here</h2><ol><li>'+esc(first)+'</li><li>'+esc(second)+'</li></ol>'
        page+='<h2>What to check</h2><p class="notice">'+esc(tip)+'</p>'
        page+=f'<footer><a href="#{related}">Related reference →</a><a href="api/workspace.md">All windows in Markdown</a></footer></article>'
        pages.append(page)
        guide.extend(['## '+title,task+'.','1. '+first+'\n2. '+second,tip,f'[Related reference]({base}#{related})'])
    nav.append('</details>')
nav.append('</section>')
guide_text='\n\n'.join(guide)+'\n'
save(docs/'api/workspace.md',guide_text)
topic_index+=f'- [workspace]({base}api/workspace.md) - Explorer windows and keyboard shortcuts\n'
native+=embed(['workspace'],guide_text)
full.append(guide_text)
for section,groups in data.items():
    nav.append('<section data-tab="'+section+'">')
    links=[(section+'/'+i['id'],esc(i['t'])) for group in groups for i in group['items']]
    for group in groups:
        topic=group['topic']
        title=group['g']
        md='# '+title+'\n\n'+group['intro']+'\n\n'
        topic_index+=f'- [{topic}]({base}api/{topic}.md) - {title}\n'
        nav.append('<details open><summary>'+esc(title)+'</summary>')
        for item in group['items']:
            key=section+'/'+item['id']
            t=esc(item['t'])
            sig=item['sig']
            search.append([key,item['t'],sig,title,' '.join(h[0] for h in (item.get('more') or [])),item['d'],item.get('code') or '',item.get('errors') or '',' '.join(' '.join(row) for row in item.get('rows') or [])])
            nav.append(f'<a href="#{key}">{t}</a>')
            article=f'<article hidden id="{key}"><small>{esc(section.title())} / {esc(title)}</small><h1>{t}</h1><pre class="sig">{esc(sig)}</pre>'
            article+=f'<div class="page_actions"><button type="button" data-example>Jump to example</button><button type="button" data-link>Copy link</button><a href="api/{topic}.md">Markdown</a></div>'
            if item is group['items'][0] and topic!='probe':
                article+='<p class="topic_intro">'+esc(group['intro'])+'</p>'
            md+='## '+item['t']+'\n\n~~~text\n'+sig+'\n~~~\n\n'
            in_list=False
            for paragraph in item['d'].split('\n'):
                if not paragraph: continue
                if paragraph.startswith('## '):
                    if in_list: article+='</ul>'
                    in_list=False
                    article+='<h2>'+esc(paragraph[3:])+'</h2>'
                    md+='#'+paragraph+'\n\n'
                    continue
                bullet=paragraph.startswith('- ')
                if in_list!=bullet: article+='<ul>' if bullet else '</ul>'
                in_list=bullet
                article+='<li>'+inline(paragraph[2:])+'</li>' if bullet else '<p>'+inline(paragraph)+'</p>'
                md+=re.sub(r'{{(.*?)}}',r'`\1`',paragraph)+'\n\n'
            if in_list: article+='</ul>'
            if item.get('src'):
                path=item['src']
                assert (docs/path).is_file()
                article+=f'<a href="{path}" download>Download {path}</a>'
                md+=f'[Download {path}]({base}{path})\n\n'
            for heading,code,*extra in [('Example',item.get('code'))]+(item.get('more') or []):
                if not code and not extra: continue
                article+='<h2>'+esc(heading)+'</h2>'
                md+='### '+heading+'\n\n'
                if extra:
                    article+='<p>'+inline(extra[0])+'</p>'
                    md+=re.sub(r'{{(.*?)}}',r'`\1`',extra[0])+'\n\n'
                if not code: continue
                if heading=='Limits':
                    article+='<p>'+inline(code)+'</p>'
                    md+=code+'\n\n'
                else:
                    article+=sample(code)
                    md+='~~~'+('json' if item['id']=='mcp' else 'lua')+'\n'+code+'\n~~~\n\n'
            if item.get('rows'):
                label='Arguments' if topic=='probe' else 'Reference table'
                article+='<h2>'+label+'</h2>'
                md+='### '+label+'\n\n'
                head=item.get('head') or ['Name','Type','Meaning']
                article+='<div class="table"><table>'
                for row in [head]+item['rows']:
                    cell='th' if row==head else 'td'
                    article+='<tr>'+''.join(f'<{cell}>{inline(val)}</{cell}>' for val in row)+'</tr>'
                    md+=' | '.join(re.sub(r'{{(.*?)}}',r'`\1`',v).replace('|','\\|') for v in row).rstrip()+'\n'
                    if row==head: md+=' | '.join(['---']*len(row))+'\n'
                article+='</table></div>'
                md+='\n'
            if item.get('errors'):
                article+='<p class="error"><strong>On failure</strong> '+inline(item['errors'])+'</p>'
                md+='**On failure** '+item['errors']+'\n\n'
            siblings=[other for other in group['items'] if other['id']!=item['id']]
            if siblings:
                pos=group['items'].index(item)
                neighbors=(siblings[pos:]+siblings[:pos])[:3]
                articles=''.join(f'<a href="#{section}/{other["id"]}">{esc(other["t"])}</a>' for other in neighbors)
                article+='<nav class="related" aria-label="In this topic"><strong>In this topic</strong>'+articles+'</nav>'
            n=links.index((key,t))
            prev,nxt=links[n-1],links[(n+1)%len(links)]
            article+=f'<footer><a href="#{prev[0]}">← {prev[1]}</a><a href="#{nxt[0]}">{nxt[1]} →</a></footer></article>'
            pages.append(article)
        nav.append('</details>')
        heading,rest=md.split('\n\n',1)
        direct='[Open this topic in the browser]('+base+'#'+section+'/'+group['items'][0]['id']+')'
        md=heading+'\n\n'+direct+'\n\n'+rest
        save(docs/f'api/{topic}.md',md)
        native+=embed([topic]+[i['id'] for i in group['items']],md)
        full.append(md)
    nav.append('</section>')
topic_index+=f'\n[hook_get_ref and hook_set_ref]({base}examples/hook_refs.lua) - typed ref, in and out parameters with hook_method and hook_original.\n'
topic_index+=f'\n[mod:patch and hook_signature]({base}examples/mod_patches.lua) - shared Lua callbacks, priorities, per-call state and cleanup. See hooks for patch_all, arguments and results.\n'
topic_index+=f'\n[All topics]({base}llms-full.txt)\n'
web_index=topic_index+f'''
[LuaBNM coding conventions]({base}skills/luabnm/SKILL.md)
[Probe walkthrough]({base}index.html#ref/probe) - scan active scripts, compare snapshots and read a field.
[Calls scene diagnostics]({base}api/scene.md) - Unity 6 component discovery and enumeration_failed.
[Native workspace]({base}index.html#ref/native-preview) - C# dump, dummy DLLs, metadata versions, recovery, Full Game Analysis, Turbo assembly scope, Unity 6000.5 layout, CPU, Strings and ARM64 previews.

Sample projects
- [LivCamera]({base}readytouse/LivCamera.zip) - camera controls
- [S1lentsClientTemplate]({base}readytouse/S1lentsClientTemplate.zip) - menus with built-in resources
- [SilentsClientTMPRO]({base}readytouse/SilentsClientTMPRO.zip) - TextMesh Pro menus
- [ZenithMenu]({base}readytouse/ZenithMenu.zip) - menu layout and sound
- [3D prop guide]({base}unityllm.txt)
'''
save(docs/'llms.txt',web_index)
save(docs/'llms-full.txt',web_index+'\n'+'\n'.join(full))
save(source,native+embed(['','index'],topic_index)+'    return nullptr;\n}\n')
assert len(search)==len({r[0] for r in search})
save(docs/'assets/search.json',json.dumps(search,ensure_ascii=False,separators=(',',':')))
template=(root/'tools/index.html').read_text(encoding='utf8')
save(docs/'index.html',template.replace('@nav',''.join(nav)).replace('@pages','\n'.join(pages)).replace('@sample',sample('local camera = find_class("UnityEngine.Camera")\nlocal current = camera.main\nif is_valid(current) then\n  print(current.name, current.fieldOfView) -- Example: Main Camera  60\nend')))
print(len(search),'pages generated')
