from pathlib import Path
import json
import os
import re
import statistics
import subprocess
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
source_path = 'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp'
fixture = (root/'tests/web.js').read_text(encoding='utf8').split('async function exercise(){')[0]
fixture += """
const editor_test_storage = new Map();
Object.defineProperty(window,'localStorage',{value:{getItem:key=>editor_test_storage.get(key)||null,setItem:(key,value)=>editor_test_storage.set(key,value),removeItem:key=>editor_test_storage.delete(key)}});
"""

def page_content(source):
    html = '12'.join(re.findall(r'R"HTML\((.*?)\)HTML"', source, re.S))
    return html.replace('<script>', '<script>'+fixture+'</script><script>', 1)

benchmark = r"""async() => {
  const wait = () => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
  const ed = ue('editor'),hl = ue('highlight'),inputs = [],scrolls = [];
  if(!ed.clientHeight)throw Error('Hierarchy Lua console is not visible');
  const text = Array.from({length:3600},(_,i)=>'local value_'+i+' = math.floor('+i+' / 2) -- row '+i).join('\n');
  for(let i=0;i<5;i++){
    const start = performance.now();
    ed.value = text+'\n-- cycle '+i;
    ed.dispatchEvent(new InputEvent('input',{inputType:'insertFromPaste'}));
    await wait();
    hl.getBoundingClientRect();
    inputs.push(performance.now()-start);
  }
  for(let i=0;i<8;i++){
    const start = performance.now();
    ed.scrollTop = 5000+i*500;
    await wait();
    hl.getBoundingClientRect();
    scrolls.push(performance.now()-start);
  }
  return {input_ms:inputs,scroll_ms:scrolls,characters:text.length,spans:hl.querySelectorAll('span').length};
}"""

def replace_text(editor, text):
    editor.evaluate("(ed,text)=>{ed.focus();ed.value=text;ed.setSelectionRange(text.length,text.length);ed.scrollTop=0;ed.dispatchEvent(new InputEvent('input',{inputType:'insertFromPaste'}));}",text)

def run_benchmark(page, label):
    result = page.evaluate(benchmark)
    print(json.dumps({**result, 'label':label,
                      'input_median_ms':round(statistics.median(result['input_ms']), 1),
                      'scroll_median_ms':round(statistics.median(result['scroll_ms']), 1)}))
    return result

with sync_playwright() as playwright:
    browser = playwright.chromium.launch(executable_path=os.environ.get('CHROMIUM_BIN','/usr/bin/chromium'),headless=True,args=['--no-sandbox'])
    baseline = os.environ.get('EDITOR_BASELINE')
    if baseline:
        page = browser.new_page(viewport={'width':1280,'height':900})
        page.route('https://**',lambda route:route.abort())
        source = subprocess.check_output(['git', 'show', f'{baseline}:{source_path}'],cwd=root,text=True)
        page.set_content(page_content(source),wait_until='domcontentloaded')
        run_benchmark(page,'baseline')
        page.close()

    edited = page_content((root/source_path).read_text(encoding='utf8'))
    sample_path = os.environ.get('EDITOR_SAMPLE')
    sample = Path(sample_path).read_text(encoding='utf8') if sample_path else None
    for width in (1280,390):
        page = browser.new_page(viewport={'width':width,'height':900})
        errors = []
        page.on('pageerror',lambda error:errors.append(str(error)))
        page.route('https://**',lambda route:route.abort())
        page.set_content(edited,wait_until='domcontentloaded')
        page.wait_for_function("document.getElementById('ue_editor').clientHeight>80")
        hierarchy = page.locator('#ue_editor')
        result = run_benchmark(page, f'viewport-{width}')
        assert result['spans']<1000,result
        if sample:
            replace_text(hierarchy,sample)
            page.wait_for_function("document.querySelectorAll('#ue_highlight span').length>0")
            assert hierarchy.input_value()==sample
            assert page.locator('#ue_highlight .code_line').count()<100
            assert not page.evaluate("fixture_calls.some(([url])=>url.endsWith('lua/exec'))")
            print(f'PASS {width}px: supplied script preview only ({sample.count(chr(10))+1} lines, {len(sample)} characters)')

        text = 'local value = 0xff\n--[==[ opening <tag>\n'+'<long-comment>\n'*3500+']==]\nlocal text = [=[a\nb]=]\nprint(0x1.8p+2)'
        replace_text(hierarchy,text)
        hierarchy.evaluate('(ed)=>ed.scrollTop=0')
        page.wait_for_function("document.querySelector('#ue_highlight .c-kw')?.textContent==='local'")
        assert page.locator('#ue_highlight .c-cm').first.text_content()=='--[==['
        assert page.locator('#ue_highlight long-comment').count()==0
        assert page.evaluate("""() => {
          const ed=ue('editor'),hl=ue('highlight');
          return getComputedStyle(ed).fontFamily===getComputedStyle(hl).fontFamily &&
                 getComputedStyle(ed).fontSize===getComputedStyle(hl).fontSize &&
                 getComputedStyle(ed).lineHeight===getComputedStyle(hl).lineHeight;
        }""")
        hierarchy.evaluate('(ed)=>ed.scrollTop=50000')
        page.wait_for_function("document.querySelector('#ue_highlight .c-cm')?.textContent==='<long-comment>'")
        hierarchy.evaluate('(ed)=>ed.scrollTop=ed.scrollHeight')
        page.wait_for_function("document.getElementById('ue_highlight').textContent.includes('0x1.8p+2')")
        assert page.locator('#ue_highlight .c-nm').last.text_content()=='0x1.8p+2'
        assert 'b]=]' in page.locator('#ue_highlight .c-st').all_text_contents()
        assert hierarchy.input_value()==text

        replace_text(hierarchy,'\tlocal x = "'+'a'*3100+'"')
        hierarchy.evaluate('(ed)=>ed.scrollLeft=5000')
        page.wait_for_function("""() => {
          const ed=ue('editor'),line=ue('highlight').firstElementChild;
          return ed.scrollLeft>1000&&Math.abs(new DOMMatrixReadOnly(getComputedStyle(line).transform).m41-(5-ed.scrollLeft))<1;
        }""")
        assert page.locator('#ue_highlight .c-st').count()==0
        assert hierarchy.input_value().startswith('\tlocal x')
        replace_text(hierarchy,'local x = 1')
        page.keyboard.press('End')
        page.keyboard.press('Tab')
        assert hierarchy.input_value()=='local x = 1    '
        page.keyboard.press('Control+z')
        assert hierarchy.input_value()=='local x = 1'

        hierarchy.dispatch_event('compositionstart')
        assert hierarchy.evaluate("(ed)=>!ed.classList.contains('code_painted')")
        hierarchy.dispatch_event('keydown',{'key':'Enter','isComposing':True})
        assert hierarchy.input_value()=='local x = 1'
        hierarchy.dispatch_event('compositionend')
        page.wait_for_function("ue('editor').classList.contains('code_painted')")

        page.evaluate("switch_tab('lua')")
        page.wait_for_function("ws.ready&&ws.active==='main.lua'")
        main = page.locator('#lua-editor')
        replace_text(main,text)
        main.evaluate('(ed)=>ed.scrollTop=0')
        page.wait_for_function("ws.large&&document.querySelector('#lua-hl .c-kw')?.textContent==='local'")
        assert page.locator('#ws-large-note').is_visible()
        assert page.locator('#ws-gutter .code_line').count()<100
        assert page.locator('#ws-gutter .code_line').first.text_content()=='1'
        main.evaluate('(ed)=>ed.scrollTop=ed.scrollHeight')
        page.wait_for_function("document.getElementById('lua-hl').textContent.includes('0x1.8p+2')")
        assert int(page.locator('#ws-gutter .code_line').last.text_content())==len(text.splitlines())
        assert page.evaluate("ws.buf['main.lua'].dirty")
        replace_text(main,'print(42)')
        page.wait_for_function("!ws.large&&document.querySelector('#lua-hl .c-nm')?.textContent==='42'")
        assert page.evaluate("ws.buf['main.lua'].text==='print(42)'")
        assert not errors,errors
        print(f'PASS {width}px: viewport, multiline Lua, long line bounds, horizontal alignment, native undo and composition events')
        page.close()

    browser.close()
