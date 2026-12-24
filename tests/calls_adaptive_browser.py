import os
from pathlib import Path
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
source = (root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text()
section = source[source.index('let calls_seq=0;'):source.index('async function calls_watch(){')]
html = '''
<!doctype html><meta charset="utf-8">
<div id="pnl-calls" class="active"></div>
<span id="calls-feed"></span><span id="calls-status"></span><span id="calls-status-state"></span><span id="calls-log-coverage"></span>
<input id="calls-total-limit"><input id="calls-limit"><button id="calls-pause-btn"></button><button id="calls-scene-btn"></button>
<script>
let calls_epoch=0,calls_scene_on=false,mock_active=false,requests=0,seq=0;
function esc(s){return String(s);}
function calls_render(){calls_visible_count=calls_items.length;}
window.fetch=async (url)=>{
  requests++;
  if(url.includes('/status'))return {ok:true,json:async()=>({hooked:1,capacity:64,occupied:1,hits:seq,recorded:seq,muted:0,dropped:0,scene:{classes:1,queued:0}})};
  const items=mock_active?[{s:++seq,t:seq,m:1,c:'Demo',f:'Sample',a:''}]:[];
  return {ok:true,json:async()=>({session:'browser',generation:0,retained:seq,seq,latest:seq,items})};
};
''' + section + '''
calls_on_show();
</script>'''
with sync_playwright() as playwright:
    browser = playwright.chromium.launch(executable_path=os.environ.get('CHROMIUM'), args=['--no-sandbox'])
    page = browser.new_page()
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    page.set_content(html)
    page.wait_for_function("document.getElementById('calls-feed').textContent.includes('3.2 s')", timeout=12000)
    assert page.evaluate('requests') <= 8
    page.evaluate('mock_active=true')
    page.wait_for_function("document.getElementById('calls-feed').textContent.includes('0.8 s')&&calls_items.length>0", timeout=7000)
    page.evaluate("document.getElementById('pnl-calls').classList.remove('active')")
    page.wait_for_timeout(1000)
    count=page.evaluate('requests')
    page.wait_for_timeout(1700)
    assert page.evaluate('requests') == count
    assert not errors, errors
    browser.close()
    print('Calls Chromium adaptive polling: idle backoff, new log resets cadence, inactive tab stops requests')
