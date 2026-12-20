# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                   ./highlight_ui.py
#       Verify highlight preferences and large Lua files

from pathlib import Path
import os
import re
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
source = (root/'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text(encoding='utf8')
html = '12'.join(re.findall(r'R"HTML\((.*?)\)HTML"',source,re.S))
fixture = (root/'tests/web.js').read_text(encoding='utf8').split('async function exercise(){')[0]
fixture += '''
const test_storage = new Map();
Object.defineProperty(window,'localStorage',{value:{getItem:key=>test_storage.get(key)||null,setItem:(key,value)=>test_storage.set(key,value),removeItem:key=>test_storage.delete(key)}});
const original_fetch = window.fetch;
window.fetch = async (url,options) => {
    if (url === '/api/lua/exec') {
        fixture_calls.push([String(url),options]);
        const code = JSON.parse(options.body).code;
        return {ok:true,status:200,json:async()=>({output:code.includes('BNM_HIGHLIGHT_SETTINGS_OK')?'BNM_HIGHLIGHT_SETTINGS_OK':'BNM_BOUNDS\\t1'})};
    }
    return original_fetch(url,options);
};
'''
html = html.replace('<script>', '<script>'+fixture+'</script><script>',1)
with sync_playwright() as playwright:
    browser = playwright.chromium.launch(executable_path=os.environ.get('CHROMIUM_BIN','/usr/bin/chromium'),headless=True,args=['--no-sandbox'])
    for width in (1280,390):
        page = browser.new_page(viewport={'width':width,'height':900})
        errors = []
        page.on('pageerror',lambda error: errors.append(str(error)))
        page.route('https://**',lambda route: route.abort())
        page.set_content(html,wait_until='domcontentloaded')
        page.evaluate("switch_tab('settings')")
        form = page.locator('#highlight_preferences')
        assert form.is_visible()
        form.locator('[name=width_multiplier]').fill('2')
        form.locator('[name=start_width]').fill('0.035')
        form.locator('[name=end_width]').fill('0.02')
        form.locator('[name=start_color]').fill('#ff0000')
        form.locator('[name=end_color]').fill('#0000ff')
        form.locator('[name=end_alpha]').fill('0.5')
        form.locator('[type=submit]').click()
        page.wait_for_function("document.getElementById('highlight_status').textContent.startsWith('Applied')")
        assert page.evaluate("JSON.parse(localStorage.getItem('bnm.highlight')).width_multiplier") == 2
        assert page.evaluate("fixture_calls.some(([u,opt])=>u==='/api/lua/exec'&&JSON.parse(opt.body).code.includes('start_color={1,0,0,1},end_color={0,0,1,0.5}'))")
        assert page.evaluate('highlight_preferences_read().start_width') == 0.035
        page.evaluate("highlight_one(document.createElement('button'),'AB')")
        assert page.evaluate("fixture_calls.some(([u,opt])=>u==='/api/lua/exec'&&JSON.parse(opt.body).code.includes('width_multiplier=2')&&JSON.parse(opt.body).code.includes('highlight.object(wrap'))")
        form.locator('#highlight_defaults').click()
        page.wait_for_function("JSON.parse(localStorage.getItem('bnm.highlight')).width_multiplier===1")
        page.evaluate("switch_tab('lua')")
        page.wait_for_function("ws.ready&&ws.active==='main.lua'")
        page.evaluate("ws.buf['main.lua'].text=Array(3000).fill('print(1)').join('\\n');ws_render_editor()")
        assert page.locator('#ws-large-note').is_visible()
        assert page.evaluate("ws.large&&document.getElementById('lua-hl').childElementCount===0&&getComputedStyle(document.getElementById('lua-editor')).color!=='rgba(0, 0, 0, 0)'")
        page.locator('#lua-editor').fill('print(42)')
        assert not page.locator('#ws-large-note').is_visible()
        assert page.evaluate("!ws.large&&document.getElementById('lua-hl').textContent.includes('42')&&ws.buf['main.lua'].text==='print(42)'")
        page.evaluate("ws.buf['main.lua'].text='x'.repeat(180000);ws_render_editor()")
        assert page.locator('#ws-large-note').is_visible()
        assert page.evaluate("document.getElementById('lua-editor').value.length===180000")
        assert not errors, errors
        print(f'PASS {width}px: Settings apply, persistence, reset, highlight style propagation, large file and normal editor')
        page.close()
    browser.close()
