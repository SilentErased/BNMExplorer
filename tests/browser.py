# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                      ./browser.py
#        Exercise desktop, mobile and overlay UI

from pathlib import Path
import os, re, subprocess, sys, tempfile
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as work, sync_playwright() as playwright:
    fixture = Path(work) / 'fixture.html'
    subprocess.run([sys.executable, str(root/'tests/web.py'), str(fixture)], check=True)
    browser = playwright.chromium.launch(executable_path=os.environ.get('CHROMIUM_BIN', '/usr/bin/chromium'), headless=True, args=['--no-sandbox'])
    for fragment, width in [('scanner',1280), ('all',1280), ('all',390)]:
        page = browser.new_page(viewport={'width':width,'height':900})
        page.route('https://fonts.googleapis.com/**', lambda route: route.abort())
        page.route('https://fonts.gstatic.com/**', lambda route: route.abort())
        messages = []
        page.on('console', lambda message: messages.append(message.text))
        page.on('pageerror', lambda error: messages.append('FAIL '+str(error)))
        html = fixture.read_text().replace('location.hash', repr('#'+fragment)).replace('new URL(url,location.href)', "new URL(url,'http://127.0.0.1:8765/')")
        page.set_content(html, wait_until='domcontentloaded')
        for _ in range(120):
            if any(message.startswith(('DONE','FAIL')) for message in messages): break
            page.wait_for_timeout(100)
        relevant = [message for message in messages if message.startswith(('PASS','DONE','FAIL'))]
        print('CASE', fragment, width, *relevant, sep='\n')
        assert any(message.startswith('DONE') for message in relevant) and not any(message.startswith('FAIL') for message in relevant)
        page.close()
    page = browser.new_page(viewport={'width':900,'height':600})
    script = (root/'docs/examples/signal_imgui.lua').read_text()
    html = re.search(r'local page = \[=\[(.*?)\]=\]',script,re.S).group(1)
    page.set_content('<script>window.events=[];window.web={send:async value=>events.push(value),onstate:null};</script>'+html)
    title = page.locator('#title').bounding_box()
    page.mouse.move(title['x']+40,title['y']+8)
    page.mouse.down()
    page.mouse.move(400,200,steps=8)
    page.mouse.up()
    window = page.locator('#win').bounding_box()
    assert window['x']>200 and window['y']>100
    page.locator('#title').click()
    assert not page.locator('.imgui-body').is_visible()
    page.locator('#title').click()
    page.locator('#back').click()
    assert page.evaluate('events.includes("view:180:12:3.2:0:1")')
    page.get_by_text('Reticle', exact=True).click()
    assert page.locator('#reticle_toggle').is_checked()
    assert page.locator('#reticle').is_visible()
    page.locator('[data-tab=player]').click()
    page.locator('#jump').evaluate("el=>{el.value='1.5';el.dispatchEvent(new Event('input'))}")
    page.locator('#apply').click()
    assert page.evaluate('events.includes("jump:1.5")')
    page.evaluate('web.onstate(JSON.stringify({status:"Applied",jump:1.5}))')
    assert page.locator('#jump_current').inner_text()=='1.500'
    page.locator('#restore').click()
    assert page.evaluate('events.includes("restore")')
    print('PASS draggable overlay, collapse, orbit, jump apply, status, reticle, restore')
    browser.close()
