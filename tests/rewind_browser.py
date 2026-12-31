import argparse
import struct
import http.server
import re
import threading
import zipfile
import json
import time
from pathlib import Path
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description='Test the actual embedded Rewind payload and Explorer dialog in Chromium.')
parser.add_argument('--assets', type=Path, required=True)
parser.add_argument('--chromium', type=Path)
parser.add_argument('--apk', type=Path)
parser.add_argument('--binary', type=Path)
parser.add_argument('--metadata', type=Path)
parser.add_argument('--unity', default='')
parser.add_argument('--mode', choices=('fast','full','turbo','dump'), default='fast')
parser.add_argument('--repeat', action='store_true')
parser.add_argument('--assembly', default='Assembly-CSharp')
parser.add_argument('--type_filter', default='')
parser.add_argument('--output', type=Path)
args = parser.parse_args()
if bool(args.binary) != bool(args.metadata) or (args.apk and args.binary) or ((args.binary or args.apk) and not args.output):
    parser.error('Supply an APK or both input files and an output path for the recovery check')
payload = (args.assets / 'rewind_payload.bin').read_bytes()
manifest = (args.assets / 'rewind_manifest.hpp').read_text()
assets = {path: (int(offset), int(size), mime, compressed == 'true') for path, offset, size, mime, compressed in
          re.findall(r'\{"([^\"]+)", (\d+), (\d+), "([^\"]+)", (true|false)\}', manifest)}
source = (root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text()
start = source.index('<dialog id="rewind-panel"')
end = source.index('</dialog>', start) + len('</dialog>')
js = source[source.index('let rewind_files='):source.index('async function download_dump(){')]
page_bytes = ('<!doctype html><meta charset=utf-8><button id="open" onclick="open_rewind_dump()">Open</button>' + source[start:end] + '<script>' + js + '</script>').encode()


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, fmt, *values):
        pass

    def do_GET(self):
        if self.path == '/':
            data, mime, encoded = page_bytes, 'text/html', False
        elif self.path == '/rewind/status':
            data, mime, encoded = b'{"enabled":true}', 'application/json', False
        elif self.path in assets:
            offset, length, mime, encoded = assets[self.path]
            data = payload[offset:offset + length]
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type', mime)
        self.send_header('Content-Length', str(len(data)))
        if encoded:
            self.send_header('Content-Encoding', 'gzip')
        self.end_headers()
        self.wfile.write(data)


server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
try:
    with sync_playwright() as playwright:
        opts = {'headless': True, 'args': ['--disable-dev-shm-usage']}
        if args.chromium:
            opts['executable_path'] = str(args.chromium)
        browser = playwright.chromium.launch(**opts)
        page = browser.new_page(accept_downloads=True)
        page.on('console', lambda message: print(message.text, flush=True) if message.text.startswith('REWIND: ') else None)
        page.goto(f'http://127.0.0.1:{server.server_port}/')
        page.evaluate("new MutationObserver(()=>console.log('REWIND: '+document.getElementById('rewind-recovery-status').textContent)).observe(document.getElementById('rewind-recovery-status'),{childList:true,subtree:true})")
        page.locator('#open').click()
        page.wait_for_function("!document.getElementById('rewind-start').disabled")
        page.locator('#rewind-manual').click()
        page.wait_for_function("document.getElementById('rewind-recovery-status').textContent.startsWith('Manual input ready')")
        metadata = bytearray(256)
        struct.pack_into('<IIII', metadata, 0, 0xfab11baf, 29, 256, 0)
        strings = b'\0Game.dll\0Tools.dll\0Game\0Tools\0'
        images = bytearray(80)
        assemblies = bytearray(128)
        for i, name in enumerate([b'Game', b'Tools']):
            struct.pack_into('<ii', images, 40*i, strings.index(name+b'.dll'), i)
            struct.pack_into('<i', assemblies, 64*i, i)
            struct.pack_into('<i', assemblies, 64*i+16, strings.index(name+b'\0'))
        for index, content in [(2,strings),(20,images),(21,assemblies)]:
            struct.pack_into('<ii', metadata, 8+index*8, len(metadata), len(content))
            metadata.extend(content)
        page.locator('#rewind-metadata').set_input_files({'name':'test.dat','mimeType':'application/octet-stream','buffer':bytes(metadata)})
        page.locator('#rewind-picker summary').click()
        page.wait_for_function("document.querySelectorAll('#rewind-scope-list input').length===2",timeout=120000)
        assert page.locator('#rewind-scope-list input').count()==2, page.locator('#rewind-scope-list').inner_text()
        page.locator('#rewind-scope-list input[value=Tools]').uncheck()
        assert page.locator('#rewind-assembly').input_value()=='Game'
        page.locator('#rewind-picker summary').click()
        print('Embedded metadata picker passed', flush=True)
        page.locator('#rewind-binary').set_input_files({'name': 'small.so', 'mimeType': 'application/octet-stream', 'buffer': b'bad!'})
        page.locator('#rewind-metadata').set_input_files({'name': 'small.dat', 'mimeType': 'application/octet-stream', 'buffer': b'bad!'})
        page.locator('#rewind-unity').fill(args.unity)
        page.locator('#rewind-assembly').fill(args.assembly)
        page.locator('#rewind-type-filter').fill(args.type_filter)
        page.locator('#rewind-mode').select_option(args.mode)
        page.locator('#rewind-start').click()
        page.wait_for_function("document.getElementById('rewind-recovery-status').textContent.includes('too small')", timeout=120000)
        print('Embedded worker and invalid-input check passed', flush=True)
        if args.binary or args.apk:
            def choose_inputs():
                page.locator('#rewind-manual').click()
                page.wait_for_function("document.getElementById('rewind-recovery-status').textContent.startsWith('Manual input ready')")
                if args.apk:
                    page.locator('#rewind-apk').set_input_files(str(args.apk.resolve()))
                else:
                    page.locator('#rewind-binary').set_input_files(str(args.binary.resolve()))
                    page.locator('#rewind-metadata').set_input_files(str(args.metadata.resolve()))
                page.locator('#rewind-unity').fill(args.unity)
                page.locator('#rewind-assembly').fill(args.assembly)
                page.locator('#rewind-type-filter').fill(args.type_filter)
                page.locator('#rewind-mode').select_option(args.mode)
            choose_inputs()
            if args.mode == 'dump':
                page.locator('#rewind-picker summary').click()
                page.locator('#rewind-scope-list input').first.wait_for(timeout=90000)
                selected_count=page.locator('#rewind-scope-list input:checked').count()
                print('Selected assemblies',selected_count,flush=True)
                assert selected_count>0
                page.locator('#rewind-picker summary').click()
            start_time=time.monotonic()
            with page.expect_download(timeout=1200000) as download:
                page.locator('#rewind-start').click()
            download.value.save_as(str(args.output.resolve()))
            with zipfile.ZipFile(args.output) as archive:
                assert archive.testzip() is None
                if args.mode == 'dump':
                    info=json.loads(archive.read('recovery-summary.json'))
                    assert selected_count==info['assemblies_written']==sum(n.startswith('DummyDll/') and n.endswith('.dll') for n in archive.namelist())>0
                    assert info['method_count']>0 and info['type_count']>0 and archive.getinfo('dump.cs').file_size>0
                else:
                    assert 'recovery-report.tsv' in archive.namelist()
                assert any(name.endswith('.cs') for name in archive.namelist())
                assert any(name.endswith('.dll') for name in archive.namelist())
                summary=json.loads(archive.read('recovery-summary.json'))
                assert summary['mode']==args.mode and summary['key']
                print('Recovery summary',json.dumps(summary),flush=True)
            print('Recovery ZIP verified, seconds:',round(time.monotonic()-start_time,1),flush=True)
            if args.repeat:
                page.wait_for_function("document.getElementById('rewind-cache-status').textContent.startsWith('Cached:')",timeout=30000)
                page.reload();page.locator('#open').click()
                page.wait_for_function("document.getElementById('rewind-cache-status').textContent.startsWith('Cached:')",timeout=30000)
                choose_inputs();start_time=time.monotonic()
                with page.expect_download(timeout=120000) as cached:
                    page.locator('#rewind-start').click()
                cached_path=args.output.with_name('cached-'+args.output.name);cached.value.save_as(str(cached_path.resolve()))
                assert cached_path.read_bytes()==args.output.read_bytes()
                assert 'No reanalysis' in page.locator('#rewind-recovery-status').inner_text()
                print('Exact cached ZIP reused, seconds:',round(time.monotonic()-start_time,1),flush=True)
        browser.close()
finally:
    server.shutdown()
