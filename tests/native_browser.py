import os
import re
import json
from pathlib import Path
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
src = root/'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp'
page_html = '12'.join(re.findall(r'R"HTML\((.*?)\)HTML"',src.read_text(),re.S))
fixture = (root/'tests/web.js').read_text().split('async function exercise(){')[0]
fixture += r'''
const native_mock_fetch=window.fetch;
let paused=false,entry='0x0';
window.fetch=async (url,options)=>{
  if(!url.startsWith('/api/native'))return native_mock_fetch(url,options);
  const reply=body=>new Response(JSON.stringify(body));
  if(url.endsWith('/debug')){
    const action=options.body.get('action');
    if(action==='pause'||action==='hook'){paused=action==='pause';entry='0x1000'}
    if(action==='stop'){entry='0x0';paused=false}
    if(action==='resume')paused=false;
    return reply({ok:true,entry,address:'0x1000',paused,serial:3,tid:4,editable:2,registers:{x1:'0x22'},frames:['Game.A::B']});
  }
  const action=new URL(url,location.href).searchParams.get('action');
  if(action==='list'){
    const offset=Number(new URL(url,location.href).searchParams.get('offset'));
    return reply({items:Array.from({length:80},(_,i)=>({address:'0x'+(4096+offset+i).toString(16),name:'Example::Method'+(offset+i)})),next:offset<160?offset+80:0});
  }
  if(action==='pseudo')return reply({text:'return 3;',count:2,blocks:1});
  if(action==='xrefs')return reply({items:[{address:'0x1040',op:'bl',name:'Test'}],next:0,size:2048});
  return reply({package:'com.example.fixture',rewind:false,entry:'0x1000',address:'0x1000',offset:'0x100',delta:'0x0',name:'Test::Method',size:12,rows:[
    {address:'0x1000',offset:'0x100',instruction:'bl 0x1008',bytes:entry==='0x1000'?'00 00 00 00':'02 00 00 94',target:'0x1008',note:'Game::Test'},
    {address:'0x1004',offset:'0x104',instruction:'ldr w1, [x0, #16]',field:'score',bytes:'01 10 40 B9'},
    {address:'0x1008',offset:'0x108',instruction:'adr x2, 0x1110',literal:'<img src=x>',bytes:'42 08 00 10'}]});
};
'''
html=page_html.replace('<script>', '<script>'+fixture+'</script><script>',1)
with sync_playwright() as runtime:
    browser=runtime.chromium.launch(executable_path=os.getenv('CHROMIUM_BIN','/usr/bin/chromium'),args=['--no-sandbox'])
    for width in [390,1280]:
        page=browser.new_page(viewport={'width':width,'height':900})
        errors=[]
        page.on('pageerror',lambda error:errors.append(str(error)))
        page.route('**/*',lambda route:route.fulfill(content_type='text/html',body=html) if route.request.resource_type=='document' else route.abort())
        page.goto('http://localhost:4192/')
        page.evaluate("native_open('0x1000')")
        rows=page.locator('#native_rows')
        assert '↓ Game::Test' in rows.inner_text() and 'this.score?' in rows.inner_text()
        assert rows.locator('img').count()==0 and '<img src=x>' in rows.inner_text()
        assert page.locator('#native_context').is_hidden()==(width<1100)
        rows.locator('tbody tr').nth(1).locator('td').nth(4).click(button='right')
        assert page.locator('#native_menu').is_visible()
        assert page.locator('#native_patch_at').input_value()=='0x1004'
        page.keyboard.press('Escape')
        page.locator('#native_actions').click()
        page.locator('#native_menu').get_by_text('Method strings').click()
        page.wait_for_function("document.getElementById('native_result').textContent.includes('ASCII references')")
        assert page.locator('#native_result img').count()==0
        page.locator('#native_actions').click()
        page.locator('#native_menu').get_by_text('Breakpoint & registers').click()
        page.evaluate("native_command('pause')")
        page.wait_for_function("native_paused==='0x1000'")
        page.wait_for_function("native_data.rows[0].bytes==='00 00 00 00'",timeout=3500)
        assert page.locator('#native_patch_at').input_value()=='0x1004'
        assert rows.locator('tbody tr.native_hit').count()==1
        assert '●' in rows.inner_text() and 'x1' in page.locator('#native_regs').inner_text()
        assert page.locator('#native_regs_grid .reg_name').first.inner_text()=='x1'
        assert page.locator('#native_regs_grid .reg_value').first.inner_text()=='0x22'
        assert page.locator('#native_frames_list button').count()==1 and 'Game.A::B' in page.locator('#native_frames_list').inner_text()
        assert page.locator('#native_info_state').inner_text().startswith('PAUSED 0x1000')
        assert page.locator('#native_run').is_enabled()
        page.keyboard.press('Control+g')
        assert page.evaluate("document.activeElement.id")=='native_query'
        page.locator('#native_find').focus()
        page.keyboard.press('Escape')
        page.evaluate("native_command('resume')")
        page.wait_for_function("!native_paused")
        page.evaluate("native_command('stop')")
        page.wait_for_function("native_el('info_state').textContent==='No breakpoint'")
        page.wait_for_function("native_data.rows[0].bytes==='02 00 00 94'",timeout=3500)
        assert page.locator('#native_run').is_disabled()
        page.evaluate("native_refresh(true)")
        assert 'unchanged' in page.locator('#native_status').text_content()
        page.evaluate("native_panel('patch')")
        page.locator('#native_asm').fill('add x0, x1, #4')
        page.evaluate('native_preview()')
        assert page.locator('#native_patch_hex').input_value()=='20 10 00 91'
        page.evaluate("native_panel('')")
        rows.locator('tbody tr').first.locator('td').nth(4).click()
        page.evaluate("window.ask_value=async()=>'<b>demo</b>';native_note()")
        assert '<b>demo</b>' in rows.inner_text() and rows.locator('b').count()==0
        page.evaluate("native_analyze('xrefs')")
        assert 'bl Test' in page.locator('#native_result').inner_text()
        assert page.locator('#native_pseudo').is_hidden()
        page.evaluate("native_data.rows[0].bytes='00 00 00 00';native_render()")
        assert 'demo' not in rows.inner_text()
        page.evaluate("native_data.rows[0].bytes='02 00 00 94';native_render()")
        with page.expect_download() as download:
            page.evaluate("native_analyze('export')")
        result=json.loads(download.value.path().read_text())
        assert len(result['rows'])==3 and result['notes']['0x100']=='<b>demo</b>'
        page.evaluate('native_list(0)')
        for count in (160,240):
            rows.evaluate('node=>node.scrollTop=node.scrollHeight')
            page.wait_for_function('count=>native_methods.items.length===count',arg=count)
        rows.evaluate('node=>node.scrollTop=node.scrollHeight')
        page.wait_for_function("native_el('rows').textContent.includes('Method239')")
        assert rows.locator('button').count()<80
        page.locator('#native_find').fill('method137')
        assert rows.locator('button').count()==1
        assert 'Method137' in rows.inner_text()
        assert not errors,errors
        page.close()
        print('Native UI passed',width)
    browser.close()
