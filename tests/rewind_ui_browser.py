import os
import json
import base64
import http.server
import io
import threading
import zipfile
from pathlib import Path
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
source = (root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text()
start = source.index('<dialog id="rewind-panel"')
end = source.index('</dialog>', start) + len('</dialog>')
script = source[source.index('let rewind_files='):source.index('async function download_dump(){')]
script += '''
try{if(localStorage.getItem('bnm.rewind.active')==='1')open_rewind_dump();}catch{}
window.addEventListener('pagehide',()=>{try{rewind_session?.postMessage({kind:'detach'});}catch{}});
'''
session_script = (root / 'third_party/rewind/src/Rewind.Web/wwwroot/session.js').read_bytes()
page_bytes = ('<!doctype html><meta charset=utf-8><button id="open" onclick="open_rewind_dump()">Open</button>' + source[start:end] + '<script>' + script + '</script>').encode()
archive = io.BytesIO()
with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED) as output:
    output.writestr('src/Assembly-CSharp/Example.cs', '<script>not executable</script>')
    output.writestr('recovery-report.tsv', 'gap')
    output.writestr('recovery-summary.json', json.dumps(dict(engine_id='bnm-rewind-full-analysis-6', source_types=1, source_expected=1, label='Portable', assembly='Game,Tools', type_filter='', unity='6000.3.12f1', mode='full', key='A'*64)))
encoded = base64.b64encode(archive.getvalue()).decode()
worker_script = f"""
self.onmessage=({{data}})=>{{
  let done=data.checkpoint?.parts?.[0]?4:0;
  self.postMessage({{kind:'input_ready',input:{{binary:new Blob(['binary']),metadata:new Blob(['metadata']),versionHead:new Uint8Array(0)}},hashes:['a','b']}});
  const timer=setInterval(()=>{{
    done++;
    self.postMessage({{kind:'progress',phase:'recover_methods',message:'Recovering '+done,done,total:40}});
    if(done===4){{
      self.postMessage({{kind:'checkpoint_meta',meta:{{count:2,snapshot:'fixture',hashes:['a','b'],method_shards:true}}}});
      self.postMessage({{kind:'checkpoint_part',index:0,part:{{bytes:new Blob(['part']),summary:{{key:'test'}}}}}});
    }}
    if(done===40){{
      clearInterval(timer);
      self.postMessage({{kind:'result',key:'test',label:'Reload fixture',bytes:Uint8Array.from(atob('{encoded}'),c=>c.charCodeAt(0))}});
    }}
  }},250);
}};
""".encode()


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, fmt, *values):
        pass

    def do_GET(self):
        if self.path == '/':
            body, content_type = page_bytes, 'text/html'
        elif self.path == '/api/assemblies':
            body, content_type = b'["Game.dll","Tools.dll","System.dll"]', 'application/json'
        elif self.path == '/rewind/status':
            body, content_type = b'{"enabled":true}', 'application/json'
        elif self.path == '/rewind/session.js':
            body, content_type = session_script, 'text/javascript'
        elif self.path == '/rewind/worker.js':
            body, content_type = worker_script, 'text/javascript'
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type', content_type)
        self.end_headers()
        self.wfile.write(body)


server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
try:
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(executable_path=os.environ.get('CHROMIUM'), args=['--no-sandbox'])
        page = browser.new_page()
        page.goto(f'http://127.0.0.1:{server.server_port}/')
        attempts = []
        def export_route(route):
            request = route.request
            attempts.append((request.method, request.url.split('/api/')[-1]))
            if request.method == 'POST':
                route.fulfill(json={'ok': True})
            elif len(attempts) == 1:
                route.fulfill(status=409,json={'feature':'assembly','can_resume':True,'error':'Interrupted'})
            elif len(attempts) == 3:
                route.fulfill(body='test')
            else:
                route.fulfill(status=507,json={'feature':'assembly','can_resume':False,'error':'No space left'})
        page.route('**/api/**',export_route)
        page.evaluate("void assembly_download('/api/dump','dump.cs')")
        with page.expect_download() as downloaded:
            page.get_by_text('Re-enable and retry',exact=True).click()
        assert downloaded.value.suggested_filename=='dump.cs'
        assert attempts==[('GET','dump'),('POST','recovery?feature=assembly'),('GET','dump')]
        page.evaluate("void assembly_download('/api/dump/dummy.zip','dummy.zip','Game.dll')")
        page.get_by_text('No space left',exact=True).wait_for()
        assert not page.get_by_text('Re-enable and retry',exact=True).count()
        page.get_by_text('Offline C# + DLLs',exact=True).click()
        page.locator('#rewind-panel').wait_for()
        assert page.locator('#rewind-mode').input_value()=='dump'
        assert page.locator('#rewind-assembly').input_value()=='Game.dll'
        assert len(attempts)==4
        page.unroute('**/api/**',export_route)
        page.reload()
        page.locator('#open').click()
        page.wait_for_function("document.getElementById('rewind-cache-status').textContent==='No saved recovery.'")
        page.locator('#rewind-picker summary').click()
        page.locator('#rewind-scope-list input[value=Game]').wait_for()
        page.locator('#rewind-picker').get_by_text('None',exact=True).click()
        page.locator('#rewind-scope-list input[value=Game]').check()
        page.locator('#rewind-scope-list input[value=Tools]').check()
        assert page.locator('#rewind-assembly').input_value() == 'Game, Tools'
        page.locator('#rewind-scope-search').fill('system')
        assert page.locator('#rewind-scope-list input:visible').count() == 1
        page.locator('#rewind-picker summary').click()
        page.locator('#rewind-import').set_input_files({'name':'shared.zip','mimeType':'application/zip','buffer':archive.getvalue()})
        page.wait_for_function("document.getElementById('rewind-cache-status').textContent.startsWith('Cached: Portable')")
        assert page.locator('#rewind-mode').input_value() == 'full'
        assert page.locator('#rewind-assembly').input_value() == 'Game,Tools'
        page.reload()
        page.locator('#open').click()
        page.wait_for_function("document.getElementById('rewind-cache-status').textContent.startsWith('Cached: Portable')")
        assert page.evaluate('rewind_cache.key') == 'A'*64
        page.evaluate("rewind_progress('recover_methods',16,96777)")
        assert '0.017%' in page.locator('#rewind-progress-label').inner_text()
        page.evaluate("""async encoded => {
          const blob=new Blob([Uint8Array.from(atob(encoded),c=>c.charCodeAt(0))],{type:'application/zip'});
          await rewind_save_cache({blob,label:'Test APK',key:'test',assembly:'Assembly-CSharp',mode:'full',created:Date.now()});
        }""", encoded)
        assert page.locator('#rewind-cache-status').inner_text().startswith('Cached: Test APK')
        page.reload()
        page.locator('#open').click()
        page.wait_for_function("document.getElementById('rewind-cache-status').textContent.startsWith('Cached: Test APK')")
        page.locator('#rewind-filter').fill('Example.cs')
        page.locator('#rewind-files').select_option(index=0)
        page.wait_for_function("document.getElementById('rewind-preview').value.includes('not executable')")
        assert page.locator('#rewind-preview').input_value() == '<script>not executable</script>'
        page.locator('#rewind-panel').get_by_role('button',name='Close').click()
        page.evaluate("""() => {
          window.cur_asm='Assembly-CSharp.dll';window.cur_ns='';window.cur_cls='Example';
          const panel=document.createElement('div');panel.id='pnl-code';
          panel.innerHTML='<button id="inline" onclick="rewind_show_class_inline(this)">Recovered C# · local</button><div id="class-pages"></div><pre id="class_source">metadata</pre>';
          document.body.append(panel);
        }""")
        page.evaluate("rewind_show_class_inline(document.getElementById('inline'),true)")
        assert page.locator('#class_source').is_visible()
        assert 'unverified' in page.locator('#inline').inner_text()
        page.locator('#inline').click()
        page.wait_for_function("document.querySelector('#rewind-class-view pre')?.textContent.includes('not executable')")
        assert page.locator('#rewind-class-view pre').inner_text()=='<script>not executable</script>'
        assert not page.locator('#class_source').is_visible()
        assert 'unverified' in page.locator('#rewind-class-view .ws-hint').inner_text()
        page.locator('#inline').click();assert page.locator('#class_source').is_visible()
        page.route('**/rewind/status',lambda route:route.fulfill(json={'enabled':True,'auto_input':True,'generation':'fresh'}))
        page.evaluate("() => {rewind_cache.input_mode='automatic';rewind_cache.input_generation='expired';}")
        page.evaluate("rewind_show_class_inline(document.getElementById('inline'),true)")
        assert page.locator('#class_source').is_visible()
        page.evaluate("() => {rewind_cache.input_generation='fresh';}")
        page.evaluate("rewind_show_class_inline(document.getElementById('inline'),true)")
        assert page.locator('#rewind-class-view').is_visible()
        page.evaluate('rewind_detach_source()')
        assert page.locator('#class_source').is_visible()
        page.unroute('**/rewind/status')
        page.locator('#open').click()
        page.evaluate("rewind_progress('Recovering methods',6,10)")
        assert page.locator('#rewind-progress').get_attribute('value') == '60'
        page.evaluate("rewind_progress('Matching',0,0)")
        assert page.locator('#rewind-progress').get_attribute('value') is None
        page.get_by_role('button', name='Clear local cache').click()
        page.wait_for_function("document.getElementById('rewind-cache-status').textContent==='Local cache cleared.'")
        page.reload()
        page.locator('#open').click()
        page.wait_for_function("document.getElementById('rewind-cache-status').textContent==='No saved recovery.'")
        page.locator('#rewind-manual').click()
        page.wait_for_function("!document.getElementById('rewind-start').disabled")
        page.locator('#rewind-apk').set_input_files({'name':'fixture.apk','mimeType':'application/octet-stream','buffer':b'fixture'})
        page.locator('#rewind-assembly').fill('Game')
        page.locator('#rewind-start').click()
        page.wait_for_function("document.getElementById('rewind-progress').value>=12",timeout=120000)
        before = page.locator('#rewind-progress').evaluate('(element)=>element.value')
        page.locator('#rewind-panel').get_by_role('button',name='Close').click()
        page.wait_for_function("before=>document.getElementById('rewind-progress').value>before",arg=before)
        page.locator('#open').click()
        assert page.locator('#rewind-cancel').is_enabled()
        page.wait_for_function('''async()=>new Promise(resolve=>{
          const request=indexedDB.open('bnmexplorer_rewind',1);
          request.onsuccess=()=>{
            const db=request.result,tx=db.transaction('recovery','readonly'),store=tx.objectStore('recovery');
            const cursor=store.openCursor();
            cursor.onsuccess=()=>{
              const row=cursor.result;
              if(!row){db.close();resolve(false);return;}
              if(String(row.key).startsWith('checkpoint:')&&String(row.key).endsWith(':0')){db.close();resolve(true);return;}
              row.continue();
            };
          };
          request.onerror=()=>resolve(false);
        })''',timeout=120000)
        page.reload()
        page.wait_for_function("document.getElementById('rewind-panel').open",timeout=120000)
        page.wait_for_function("document.getElementById('rewind-cache-status').textContent.startsWith('Cached: Reload fixture')",timeout=120000)
        assert not page.locator('#rewind-cache-download').is_disabled()
        browser.close()
        print('Rewind Chromium inline class preview, deflate preview, IndexedDB cache persistence, clear, progress, reload recovery passed')
finally:
    server.shutdown()
