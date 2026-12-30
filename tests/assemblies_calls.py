import os
from pathlib import Path
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
source = (root/'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text()
tree = source[source.index('const assembly_icons='):source.index('const ms={')]
calls = source[source.index('let calls_scene_on=false'):source.index('async function calls_unwatch(')]
fixture = '''<!doctype html><meta charset="utf-8">
<input id="tree-q"><div style="height:240px;overflow:auto" id="tree-root"></div>
<input type="number" id="calls-capacity" value="64"><input type="number" id="calls-seconds" value="10"><input id="calls-auto">''' + source[source.index('<select class="inp" id="calls-start-mode"'):source.index('</select>',source.index('id="calls-start-mode"'))+9] + '''<input id="scene_classes">
<script>
let posted=[],warnings=0,proceed=false,selected=-1;
function calls_on_show(){}
function calls_poll_status(){}
window.confirm=()=>{warnings++;return proceed};
window.fetch=async(url,options)=>{
  if(url==='/api/calls/scene')posted.push(JSON.parse(options.body));
  const items=Array.from({length:10000},(_,i)=>({name:'Type'+String(i).padStart(5,'0'),ns:'Example'}));
  return {ok:true,json:async()=>url==='/api/assemblies'?['Test.dll']:url.startsWith('/api/allclasses')?{items:[{a:'Test.dll',name:'Result',ns:'Example'}]}:items};
};
async function load_cls(el,asm,ns,name,metadata,index){
  selected=index;
  return {fields:[{name:'Field'}],props:[{name:'Property'}],methods:[{name:'Method',params:[{t:'int'}]}],events:[{name:'Event'}]};
}
''' + tree + calls + '</script>'

with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=os.getenv('CHROMIUM'), args=['--no-sandbox'])
    page = browser.new_page()
    page.set_content(fixture)
    page.evaluate('init()')
    rows = page.locator('#tree-root button')
    rows.first.click()
    rows.nth(1).click()
    assert page.evaluate('assembly_rows.length') == 10002
    assert rows.count() <= 19
    rows.nth(2).click()
    assert 'Method(int)' in rows.all_text_contents()
    page.get_by_text('Event',exact=True).click()
    assert page.evaluate('selected') == 3
    page.eval_on_selector('#tree-root','el=>el.scrollTop=el.scrollHeight')
    page.get_by_text('Type09999',exact=True).wait_for()
    assert rows.count() <= 19
    page.fill('#tree-q','Result')
    page.evaluate('tree_filter_apply()')
    assert page.get_by_text('Result',exact=True).count() == 1
    for value, proceed in [(64,False),(65,False),(1774,True),(0,True),(1,True)]:
        page.fill('#calls-capacity',str(value))
        page.evaluate('(ok)=>{proceed=ok;return calls_toggle_scene()}',proceed)
        if value == 64:
            page.fill('#calls-seconds','17')
            page.select_option('#calls-start-mode','delay')
        if value == 0:
            page.fill('#calls-seconds','0')
    assert page.evaluate('posted.map(r=>r.ignore_seconds)') == [10,17,17,0]
    assert page.evaluate('posted.map(r=>r.mute_active)') == [True,False,False,False]
    assert page.evaluate('posted.map(r=>r.capacity)') == [64,1774,0,1]
    assert page.evaluate('warnings') == 3
    browser.close()
