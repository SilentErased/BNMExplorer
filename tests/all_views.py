from pathlib import Path
import os,re
from playwright.sync_api import sync_playwright

root=Path(__file__).resolve().parents[1]
src=(root/'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text()
html='12'.join(re.findall(r'R"HTML\((.*?)\)HTML"',src,re.S))
fixture=(root/'tests/web.js').read_text().split('async function exercise(){')[0]
html=html.replace('<script>', '<script>'+fixture+'</script><script>',1)
views=re.findall(r'id="pnl-([a-z]+)"',html)
with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=os.getenv('CHROMIUM_BIN','/usr/bin/chromium'),args=['--no-sandbox'])
    for width,height in [(360,740),(768,1024),(1280,840),(1920,1080),(844,390)]:
        page=browser.new_page(viewport={'width':width,'height':height})
        page.set_default_timeout(2200)
        errors=[]
        page.on('pageerror',lambda error:errors.append(str(error)))
        page.route('**/*',lambda route:route.fulfill(content_type='text/html',body=html) if route.request.resource_type=='document' else route.abort())
        page.goto('http://localhost:4192/')
        page.locator("#view_guide").click()
        assert page.locator("#view_help").is_visible()
        page.keyboard.press("Escape")
        page.keyboard.press('Control+k')
        assert page.locator('#view_search').is_visible()
        assert page.locator('#view_list [data-panel]').count()==len(views)
        page.locator('#view_search').fill('signal')
        page.keyboard.press('Enter')
        assert page.locator('#pnl-signal').is_visible()
        for view in views:
            page.evaluate('view=>switch_tab(view)',view)
            page.wait_for_timeout(45)
            panel=page.locator('#pnl-'+view)
            bounds=panel.bounding_box()
            assert bounds and bounds['height']>90 and bounds['x']+bounds['width']<=width+2,(view,width,bounds)
            assert page.locator('#view_title').text_content().strip()
            assert page.locator('#ue_windows_dock').bounding_box()['x']>=-1
        page.evaluate("switch_tab('lua')")
        page.locator('#output_toggle').click()
        assert page.locator('#lua-output').is_hidden()
        page.locator('#output_toggle').click()
        assert page.locator('#lua-output').is_visible()
        page.evaluate("()=>{window.answer=ask_value('Interval','Milliseconds','100',{min:1})}")
        page.locator('#value_input').fill('0')
        page.keyboard.press('Enter')
        assert page.locator('#value_box').is_visible()
        page.keyboard.press('Escape')
        assert page.evaluate('window.answer') is None
        for modal in page.locator(".modal-overlay").all():
            modal.evaluate("node=>node.classList.add('open')")
            box=modal.locator(".modal-box").bounding_box()
            assert box and box["width"]<=width and box["height"]<=height,(modal.get_attribute("id"),box)
            modal.evaluate("node=>node.classList.remove('open')")
        assert not errors,errors
        print(width,height,len(views),'views passed')
        page.close()
    browser.close()
