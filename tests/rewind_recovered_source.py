import base64
import http.server
import io
import json
import os
import threading
import time
import zipfile
from pathlib import Path
from urllib.parse import parse_qs, urlsplit
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
source = (root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text()
start = source.index('<dialog id="rewind-panel"')
end = source.index('</dialog>', start) + len('</dialog>')
rewind = source[source.index('let rewind_files='):source.index('async function download_dump(){')]
classes = source[source.index('function code_hl_type('):source.index('const insp={')]
example = 'namespace GorillaNetworking;\npublic class Example {\n  public Other.Target value;\n  public Twin ambiguous;\n  public Slow delayed;\n  string NeedleHit;\n  string literal = "<img src=x onerror=alert(1)>";\n  /* ' + '\ncomment'.join(['line'] * 260) + ' */\n' + '  public int value2 = 42;\n' * 3100 + '  string NeedleHit;\n  ' + 'x' * 20000 + ' NeedleLong;\n}\n'
archive = io.BytesIO()
with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED) as output:
    output.writestr('src/Assembly-CSharp/GorillaNetworking/Example.cs', example)
    output.writestr('src/Another/Other/Target.cs', 'namespace Other;\npublic class Target {}')
    output.writestr('src/Another/Second/Twin.cs', 'namespace Second;\npublic class Twin {}')
    output.writestr('src/Third/Second/Twin.cs', 'namespace Second;\npublic class Twin {}')
encoded = base64.b64encode(archive.getvalue()).decode()
styles = source[source.index('#rewind-class-view{'):source.index('#pnl-code .mem-bar{')]
page_bytes = ('<!doctype html><meta charset=utf-8><style>'+styles+'</style>'+'''<button id="open" onclick="open_rewind_dump()">Open</button>
<div id="tree-root"></div><div id="pnl-code"></div>''' + source[start:end] + '''<script>
var cur_asm='',cur_ns='',cur_cls='';
function esc(value){return String(value??'').replace(/[&<>"']/g,ch=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[ch]));}
function ic(){return '';}
function toggle_sidebar(){}
function switch_tab(){}
''' + rewind + classes + '</script>').encode()
rows = [
    {'a':'Assembly-CSharp.dll','ns':'GorillaNetworking','name':'Example','t':'class'},
    {'a':'Another.dll','ns':'Other','name':'Target','t':'class'},
    {'a':'Another.dll','ns':'Second','name':'Twin','t':'class'},
    {'a':'Third.dll','ns':'Second','name':'Twin','t':'class'},
    {'a':'Another.dll','ns':'Other','name':'Slow','t':'class'},
    {'a':'Another.dll','ns':'Other','name':'Missing','t':'class'},
]
requests = []
status_count = 1


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, fmt, *values):
        pass

    def do_GET(self):
        global status_count
        route = urlsplit(self.path)
        q = {key: values[0] for key, values in parse_qs(route.query, keep_blank_values=True).items()}
        requests.append((route.path, q))
        if route.path == '/':
            body, content_type = page_bytes, 'text/html'
        elif route.path == '/rewind/session.js':
            body, content_type = (root / 'third_party/rewind/src/Rewind.Web/wwwroot/session.js').read_bytes(), 'text/javascript'
        elif route.path == '/rewind/status':
            if self.headers.get('X-BNM-Rewind-Input') == 'status':
                status_count += 1
                result = {'enabled': True, 'auto_pending': status_count == 1, 'auto_input': status_count > 1, 'generation': 'test', 'unity': '2021.3.21f1'}
            else:
                result = {'enabled': True, 'auto_input': False}
            body, content_type = json.dumps(result).encode(), 'application/json'
        elif route.path == '/api/class':
            record = next((row for row in rows if (row['a'], row['ns'], row['name']) == (q.get('a'), q.get('ns'), q.get('n'))), None)
            if record is None:
                self.send_error(404)
                return
            result = {'asm': record['a'], 'ns':record['ns'], 'name':record['name'], 'type':'class', 'values':q.get('values')!='0', 'fields':[{'type':'System.Int32','name':'field','off':16,'s':False}], 'props':[], 'methods':[]}
            body, content_type = json.dumps(result).encode(), 'application/json'
        elif route.path == '/api/allclasses':
            if q.get('q') == 'Slow':
                time.sleep(0.65)
            candidates = [row for row in rows if q.get('q','').lower() in (row['ns']+'.'+row['name']).lower()]
            offset = int(q.get('cursor','0'))
            items = candidates[offset:offset+1]
            result = {'items':items, 'indexing':False, 'next_cursor':str(offset+1) if offset+1<len(candidates) else None}
            body, content_type = json.dumps(result).encode(), 'application/json'
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type', content_type)
        self.end_headers()
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass


server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
try:
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(executable_path=os.environ.get('CHROMIUM'), args=['--no-sandbox'])
        page = browser.new_page()
        errors = []
        page.on('pageerror', lambda error: errors.append(str(error)))
        page.goto(f'http://127.0.0.1:{server.server_port}/')
        page.evaluate('''async encoded => {const blob=new Blob([Uint8Array.from(atob(encoded),c=>c.charCodeAt(0))],{type:'application/zip'});await rewind_save_cache({blob,input_generation:'test',input_mode:'automatic',label:'Test APK',key:'test',assembly:'*',mode:'fast',created:Date.now()});}''', encoded)
        page.reload()
        page.evaluate("load_cls(null,'Assembly-CSharp.dll','GorillaNetworking','Example')")
        page.wait_for_function("document.querySelector('#rewind-class-view pre')?.textContent.includes('namespace GorillaNetworking')")
        assert not page.locator('#rewind-panel').is_visible()
        assert page.locator('#rewind-class-view .c-kw').count() > 5
        assert page.locator('#rewind-class-view .c-st').filter(has_text='<img').count() == 1
        assert page.locator('#rewind-class-view img').count() == 0
        assert page.locator('#rewind-class-view a').filter(has_text='Other.Target').count() == 1
        assert page.locator('#pnl-code .mem-bar').get_by_role('button',name='Generate Signature').is_visible()
        assert not page.locator('#class_source').is_visible()
        page.locator('#pnl-code .rewind-source-structure summary').click()
        assert page.locator('#class_source').is_visible()
        assert page.locator('#class_source').get_by_role('button',name='Generate Signature').is_visible()
        page.locator('#pnl-code .rewind-source-structure summary').click()
        code = page.locator('#rewind-class-view .rewind-source-code')
        assert code.text_content() == example[:len(code.text_content())]
        assert page.get_by_role('button',name='Next code').count() == 0
        assert page.get_by_role('button',name='Previous code').count() == 0
        assert code.locator('.rewind-source-row').count() < 80
        code.evaluate("node=>node.scrollTop=245*parseFloat(getComputedStyle(node).lineHeight)")
        page.wait_for_function("document.querySelector('.rewind-source-row[data-line=\"240\"]')?.textContent.includes('comment')")
        assert code.locator('.c-cm').count() >= 1
        assert code.locator('.rewind-source-row[data-line="1"]').count() == 0
        assert code.locator('*').count() < 2000
        assert page.evaluate('''text=>{const model=rewind_source_model(text);return model.count>3000&&Array.from({length:model.count},(_,i)=>text.slice(model.starts[i],model.starts[i+1])).join('')===text}''', example)
        code.evaluate("node=>{node.scrollTop=0;node.scrollLeft=0}")
        page.wait_for_function("document.querySelector('.rewind-source-row[data-line=\"1\"]')")
        search = page.get_by_role('searchbox', name='Find in recovered C#')
        search.fill('NeedleHit')
        page.wait_for_function("document.querySelector('.rewind-source-tools [role=status]').textContent==='1 of 2 matches'")
        assert code.locator('.rewind-current-hit').text_content() == 'NeedleHit'
        page.get_by_role('button',name='Next match').click()
        page.wait_for_function("document.querySelector('.rewind-source-tools [role=status]').textContent==='2 of 2 matches'&&document.querySelector('.rewind-current-hit')?.textContent==='NeedleHit'")
        assert code.evaluate('node=>node.scrollTop') > 20000
        assert code.locator('.rewind-source-row').count() < 80
        page.get_by_role('button',name='Previous match').click()
        page.wait_for_function("document.querySelector('.rewind-source-tools [role=status]').textContent==='1 of 2 matches'&&document.querySelector('.rewind-source-row[data-line=\"1\"]')")
        search.fill('NeedleLong')
        page.wait_for_function("document.querySelector('.rewind-current-hit')?.textContent==='NeedleLong'")
        assert code.evaluate('node=>node.scrollLeft') > 10000
        assert len(code.text_content()) < 4000
        page.set_viewport_size({'width':800,'height':500})
        page.wait_for_timeout(250)
        assert code.locator('.rewind-source-row').count() < 80
        assert code.locator('*').count() < 2200
        search.fill('')
        code.evaluate("node=>{node.scrollTop=0;node.scrollLeft=0}")
        page.wait_for_function("document.querySelector('.rewind-source-row[data-line=\"1\"]')")
        code.get_by_text('Twin', exact=True).click()
        page.wait_for_function("document.querySelector('.rewind-source-note')?.textContent.startsWith('Multiple exact')")
        assert page.evaluate('cur_cls') == 'Example'
        assert page.locator('.rewind-source-choices button').count() == 2
        code.get_by_text('Other.Target',exact=True).click()
        page.wait_for_function("cur_cls==='Target'&&document.querySelector('#rewind-class-view pre')?.textContent.includes('public class Target')")
        assert ('/api/class', {'a':'Another.dll','ns':'Other','n':'Target','values':'0'}) in requests
        page.get_by_role('button',name='Show metadata').click()
        assert page.locator('#class_source').is_visible()
        page.evaluate("load_cls(null,'Another.dll','Other','Missing')")
        assert 'not cached' in page.locator('[data-rewind-source]').inner_text()
        assert not page.locator('#rewind-panel').is_visible()
        page.evaluate("load_cls(null,'Assembly-CSharp.dll','GorillaNetworking','Example')")
        code.get_by_text('Slow', exact=True).click()
        page.evaluate("load_cls(null,'Another.dll','Other','Missing')")
        page.wait_for_timeout(800)
        assert page.evaluate('cur_cls') == 'Missing'
        status_count = 0
        page.locator('#open').click()
        page.wait_for_function("document.querySelector('#rewind-recovery-status').textContent.startsWith('Preparing files')")
        page.get_by_role('button',name='Recover ZIP').click()
        assert 'Wait for readiness' in page.locator('#rewind-recovery-status').inner_text()
        page.wait_for_function("document.querySelector('#rewind-recovery-status').textContent.includes('no files required')")
        page.locator('#rewind-panel').get_by_role('button',name='Close').click()
        assert not errors, errors
        browser.close()
        print('Rewind recovered class auto-cache, virtualized syntax scrolling and search, structure controls, exact/ambiguous type navigation, stale selection and automatic input readiness passed')
finally:
    server.shutdown()
