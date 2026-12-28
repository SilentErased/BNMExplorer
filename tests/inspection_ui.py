from pathlib import Path
import os,re
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
src = (root/'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text()
html = '12'.join(re.findall(r'R"HTML\((.*?)\)HTML"',src,re.S))
before = (root/'tests/web.js').read_text().split('async function exercise(){')[0]
before = before.replace("new URL(url,location.href)", "new URL(url,'http://127.0.0.1:8765/')")
html = html.replace('<script>', '<script>'+before+'</script><script>',1)
fixture = r'''
const previous=window.fetch;
window.fetch=async (url,options)=>{
  if(url.startsWith('/api/native?')){
    const p=new URLSearchParams(url.split('?')[1]);
    const address=p.get('q')==='0x104'?'0x104':'0x100';
    if(p.get('action')==='list')return Response.json({items:[{address:'0x100',name:'A::Start'}],next:0});
    return Response.json({address,name:address==='0x100'?'A::Start':'A::End',delta:'0x0',
      rows:[{address,offset:'0x0',bytes:'01 00 00 14',instruction:'b 0x104',target:'0x104',note:'A::End+0x0'}]});
  }
  if(url==='/api/calls/methods')return Response.json({methods:[{address:'0x100',n:16,recorded:12,d:4}]});
  if(url.startsWith('/api/calls/reasons?')){
    const offset=Number(new URLSearchParams(url.split('?')[1]).get('offset'));
    return Response.json({N10:123,L1:5,matches:123,evicted:0,rows:Array.from({length:offset?23:100},(_,i)=>({method:'<Test>::'+(offset+i),code:'N10',detail:'Active hook limit'}))});
  }
  return previous(url,options);
};
'''
with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=os.environ.get('CHROMIUM_BIN','/usr/bin/chromium'),args=['--no-sandbox'])
    for width in [390,1280]:
        page=browser.new_page(viewport={'width':width,'height':900})
        page.route('https://**',lambda route:route.abort())
        errors=[]
        page.on('pageerror',lambda error:errors.append(str(error)))
        page.set_content(html,wait_until='domcontentloaded')
        page.evaluate('()=>{'+fixture+'}')
        page.evaluate('native_open("A.Start")')
        assert page.locator('#pnl-native').is_visible()
        assert 'A::Start' in page.locator('#native_status').text_content()
        page.evaluate('native_capture()')
        assert '16 hits' in page.locator('#native_capture').text_content()
        page.evaluate('native_reasons()')
        assert page.locator('#calls_reason_query').input_value()=='A::Start'
        page.evaluate('document.querySelector("#calls_reasons_modal").classList.remove("open")')
        page.locator('#native_rows tbody tr td:last-child button').click()
        page.wait_for_function('document.querySelector("#native_status").textContent.startsWith("A::End")')
        page.evaluate('native_step(-1)')
        page.wait_for_function('document.querySelector("#native_status").textContent.startsWith("A::Start")')
        page.locator('#native_hex').check()
        assert page.locator('#native_rows td').count()==4
        page.evaluate('native_list(0)')
        assert page.locator('#native_rows [data-address]').count()==1
        page.evaluate('switch_tab("calls")')
        page.evaluate('calls_reasons(0)')
        assert 'N10 capacity 123' in page.locator('#calls_totals').text_content()
        assert page.locator('#calls_refusals div').count()==100
        assert '<Test>' in page.locator('#calls_refusals').text_content()
        page.locator('#calls_refusals').evaluate('el=>el.scrollTop=el.scrollHeight')
        page.wait_for_function('document.querySelectorAll("#calls_refusals div").length===123')
        page.evaluate('document.querySelector("#calls_reasons_modal").classList.remove("open")')
        assert page.locator("#tab-profiler,#pnl-profiler").count()==0
        page.evaluate("""async()=>{
          switch_tab('scene');
          await ue_open({key:'form',label:'Fixture',name:'Player',component:{ns:'Demo',name:'Player',addr:'0x1000',asm:'Assembly-CSharp.dll'}});
          ue_items=[{kind:'method',name:'SetControllerSensitivity',params:[{n:'enabled',t:'System.Boolean'},{n:'strength',t:'System.Single'}],type:'System.Single'}];
          ue_render();
          window.form_calls=[];
          ue_invoke=async(c,name,mode,args)=>{
            form_calls.push(args);
            if(form_calls.length===1)throw Error('Fixture error');
            return {value:'2.5'};
          };
        }""")
        page.locator('#ue_members .ue_eval button').first.click()
        form=page.locator('.ue_args')
        form.locator('select').select_option('true')
        form.locator('input').fill('2.5')
        form.locator('[type=submit]').click()
        assert page.locator('.ue_result').inner_text()=='Fixture error'
        assert form.locator('input').input_value()=='2.5'
        assert form.locator('select').input_value()=='true'
        form.locator('[type=submit]').click()
        assert page.locator('.ue_result').inner_text()=='2.5'
        assert page.evaluate('form_calls[1]')==[{'t':'System.Boolean','v':'true'},{'t':'System.Single','v':'2.5'}]
        assert form.count()==0
        if width>900:
            page.locator('.ue_expand').click()
            assert page.locator('.ue.insp').bounding_box()['width']>width*.9
            page.locator('.ue_expand').click()
        assert not errors,errors
        print('Inspection UI passed',width)
        page.close()
    browser.close()
