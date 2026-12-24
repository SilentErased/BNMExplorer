/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                       ./web.js
      Exercise port 4192 controls with fixtures
*/

const fixture_id=id=>document.getElementById(id);
window.addEventListener('error',e=>console.log('FAIL '+e.message+' '+e.lineno));
window.addEventListener('unhandledrejection',e=>console.log('FAIL '+e.reason));
const fixture_calls=[];
const fixture_nodes=['Main Camera','Directional Light','EventSystem','Player','Environment','Canvas','Audio Manager','Post Processing','Game Manager','Input','Navigation','UI Camera','Effects','Pool','Session'].map((name,i)=>({name,addr:String(i+1),expand:i===0||i===3,active:i!==6}));
window.fetch=async (url,options)=>{
  fixture_calls.push([String(url),options]);
  const path=String(url).split('?')[0];
  const type={ns:'Game',name:'Player',fields:[{type:'System.Single',name:'speed',val:'2.5',s:false,off:16}],props:[],methods:[]};
  const data={
    '/api/scene/branch':{nodes:String(url).includes('parent=0')?fixture_nodes:[{name:'Audio Listener',addr:'21',expand:false,active:true}],next:null},
    '/api/scene/inspect':{addr:'1',active:true,name:'Main Camera',transform:{p:[0,1.5,-5],r:[0,90,0],s:[1,1,1],addr:'20'},scripts:[{category:'builtin',name:'Camera',ns:'UnityEngine',enabled:true,addr:'22',fields:[{name:'fieldOfView',type:'System.Single',val:'60',canWrite:true},{name:'nearClipPlane',type:'System.Single',val:'0.3',canWrite:true}]}]},
    '/api/assemblies':['Assembly-CSharp.dll','UnityEngine.CoreModule.dll','UnityEngine.UI.dll','Unity.TextMeshPro.dll','mscorlib.dll','System.dll'],
    '/api/classes':[type],
    '/api/class':{...type,fields:[...type.fields,{name:'head',type:'VRMap',val:null}]},
    '/api/object/info':{ok:true,fields:[{name:'head',type:'VRMap',val:'VRMap @ 0x1234'}]},
    '/api/controller/inspect':{...type,fields:[...type.fields,{name:'enabled',type:'System.Boolean',isProp:true,val:true}],methods:[{name:'Update',params:[],ret:'System.Void',s:false}]},
    '/api/instances':{instances:[{name:'Player',addr:'A01'}]},
    '/api/search':{r:[{a:'Assembly-CSharp.dll',ns:'Game',k:'class',n:'Player',c:'Player',t:'class'}],scanned:500},
    '/api/manager':{boot_count:3,resumed:2,config:'manager.json'},
    '/api/ws/runtime_info':{unity_version:'6000.2.9f1',luabnm_version:'Lua 5.1',unity_variant:'600',renamed_methods:[]},
    '/api/fs/list':{path:'/data/files',items:[{name:'records.bin',size:24,dir:false}]},
    '/api/ws/tree':{entries:[{name:'main.lua',path:'main.lua',lua:true,size:40}]},
    '/api/ws/file':{content:'local camera = find_class("UnityEngine.Camera")\nprint(camera.main.name)'},
    '/api/ws/zips':{zips:[]},
    '/api/lua/tasks':{runtime_ready:true,tasks:[]},
    '/api/calls/status':{hooked:1,capacity:64,callback_errors:0},
    '/api/calls/log':{items:[{t:0,m:2,c:'Player',f:'Update',a:'1, true'}],seq:1},
    '/api/calls/methods':{methods:[]},
    '/api/freeze/tracker':{items:[]},
    '/api/recovery':{},
    '/api/allclasses':{items:[Object.assign({a:'Assembly-CSharp.dll'},type)],next_cursor:null},
    '/api/lua/poll':{}
  }[path]||{ok:true};
  return {ok:true,status:200,json:async()=>data,text:async()=>JSON.stringify(data)};
};
async function exercise(){
  const pause=()=>new Promise(resolve=>setTimeout(resolve,12));
  function check(condition,label){
    if(!condition)throw Error(label);
    console.log('PASS '+label);
  }
  signal_video_loop=signal_jpeg_loop=signal_status_refresh=async()=>{};
  if(location.hash==='#scanner'){
    const original=window.fetch;
    let value='123132',batches=0,stop=false;
    window.fetch=async (url,options)=>{
      const reply=data=>({ok:true,json:async()=>data});
      if(url==='/api/scanner/scripts')return reply({addresses:[...Array.from({length:940},(_,i)=>(i+4096).toString(16)),'AB'],total:941});
      if(url==='/api/object/info?addr=ab')return reply({ok:true,kind:'component',go:'fa'});
      if(url==='/api/scene/inspect?addr=fa')return reply({addr:'fa',name:'Player',active:true,transform:{},scripts:[{category:'script',name:'Motor',ns:'Game',asm:'Assembly-CSharp.dll',addr:'ab',enabled:true,fields:[{name:'jumpMultiplier',type:'System.Single',val:'1.1',canWrite:true}]}]});
      const bulk=url.startsWith('/api/scanner/batch?');
      if(bulk||url.startsWith('/api/object/info?numeric=')){
        const ids=bulk?JSON.parse(options.body):[];
        if(bulk){batches++;if(stop)scanController.abort()}
        const params=new URL(url,location.href).searchParams;
        const mode=params.get('mode');
        if(mode==='changed')check(ids[0][1]['24']==='FCE00100','previous bytes');
        if(mode==='bytes'&&batches===1)check(params.get('q')==='FC E0 ?? 00','signature sent');
        const motor={ok:true,cls:'Motor',fields:[
        {decl:'Motor',name:'jumpMultiplier',type:'Int32',offset:24,val:value,hex:value==='123132'?'FCE00100':'FDE00100'},
        {decl:'Motor',name:'speed',type:'Int32',offset:28,val:'3',hex:'03000000'}].slice(0,mode==='any'?2:1)};
        return reply(bulk?ids.map(([id])=>id==='AB'?motor:{ok:true,fields:[]}):motor);}
      return original(url,options);
    };
    switch_tab('scanner');
    scanEl('value').value='123132';
    await scanRun(false);
    check(scanRows.size===1&&scanEl('list').textContent.includes('jumpMultiplier'),'exact field');
    check(batches===8,'941 scripts in 8 batch requests');
    await open_object_ref('AB','jumpMultiplier');
    check(ue_active?.component?.addr==='ab'&&ue('filter').value==='jumpMultiplier','scanner opens component outside expanded hierarchy');
    check(ue('members').textContent.includes('jumpMultiplier'),'scanner field visible');
    ue_close();
    switch_tab('scanner');
    batches=0;
    scanEl('mode').value='bytes';
    scanEl('value').value='FC E0 ?? 00';
    await scanRun(false);
    check(scanRows.size===1&&scanEl('status').textContent.startsWith('941 scripts'),'byte signature');
    scanEl('mode').value='any';
    await scanRun(false);
    check(scanRows.size===2,'all numbers');
    const saved_rows=scanRows;
    scanRows=new Map(Array.from({length:350},(_,i)=>[i,{
      decl:'Fixture',name:'field_'+i,type:'Int32',addr:'AB',offset:i,
      val:i,hex:i===0?'':'0001',search_text:'fixture field_'+i+' int32 '+i
    }]));
    scanRender();
    check(scanEl('list').querySelectorAll('button').length===100&&!scanEl('more').hidden,'scanner bounds initial results');
    scanEl('more').click();
    check(scanEl('count').textContent.startsWith('101–200')&&scanEl('list').querySelectorAll('button').length===100,'scanner caps subsequent pages');
    scanEl('filter').value='field_349';
    scanEl('filter').dispatchEvent(new Event('input'));
    await new Promise(resolve=>requestAnimationFrame(resolve));
    check(scanEl('list').querySelectorAll('button').length===1&&scanEl('list').textContent.includes('field_349'),'scanner filters all retained results');
    scanRows=saved_rows;
    scanEl('filter').value='';
    scanRender();
    value='123133';
    scanEl('mode').value='changed';
    await scanRun(true);
    check(scanRows.size===1&&scanEl('list').textContent.includes('was 123132'),'changed field');
    scanEl('mode').value='same';
    await scanRun(true);
    check(scanRows.size===1,'unchanged');
    stop=true;
    scanEl('mode').value='any';
    await scanRun(false);
    check(scanRows.size===1&&scanEl('status').textContent.includes('Stopped'),'stop keeps results');
    stop=false;
    await load_cls(null,'Assembly-CSharp.dll','','Motor');
    await fieldSignature({name:'jumpMultiplier',off:24});
    await pause();
    const signature=document.getElementById('field-signature');
    check(signature.textContent.includes('FD E0 01 00'),'field bytes');
    signature.querySelectorAll('button')[1].click();
    check(scanEl('mode').value==='bytes'&&scanEl('value').value==='FD E0 01 00','send signature');
    console.log('DONE scanner');
    return;
  }
  let pointer=null;
  Object.defineProperty(document,'pointerLockElement',{get:()=>pointer});
  signal_stage.requestPointerLock=()=>{pointer=signal_stage;document.dispatchEvent(new Event('pointerlockchange'));};
  document.exitPointerLock=()=>{pointer=null;document.dispatchEvent(new Event('pointerlockchange'));};
  const click=id=>fixture_id(id).click();
  await pause();
  const target=location.hash.slice(1);
  if(target==='source'){await load_cls(null,'Assembly-CSharp.dll','Game','Player');return;}
  if(target==='members'){
    cur_asm='Assembly-CSharp.dll';cur_ns='Game';cur_cls='Player';
    open_controller('0xA01');
    return;
  }
  if(target==='scene'||target==='detail'||target==='all'){
    check(!fixture_calls.some(([url])=>/scene\/branch|assemblies|scene\/options/.test(url)),'passive startup');
    click('read-hierarchy');
    await pause();
    document.querySelector('#scene-tree .arr').click();
    await pause();
    check(fixture_id('scene-tree').textContent.includes('Audio Listener'),'expand');
    if(!compact.matches||target!=='scene')document.querySelector('[data-go="1"]').click();
    await pause();
    if(target!=='all')return;
    check(fixture_id('scene-insp').textContent.includes('fieldOfView'),'component fields');
    check(!fixture_calls.some(([url])=>url.includes('scene/options'))&&!document.getElementById('ue_loader'),'no loader');
    const grid=document.querySelector('#pnl-scene .scene-mgr');
    check(grid.clientHeight>innerHeight*0.8,'full workspace height');
    check(innerWidth<=900||grid.scrollWidth<=grid.clientWidth+1,'desktop grid width');
    check(fixture_id('scene-tree').clientHeight>100,'visible tree');
    check(document.querySelectorAll('#pnl-scene .scene-mgr>.ue').length===4,'four windows');
    const title=document.querySelector('.ue_title');
    title.querySelector('span').click();
    check(!ue('menu').hidden,'windows menu');
    title.querySelector('button').click();
    check(title.parentElement.classList.contains('fold'),'minimize');
    title.querySelector('button').click();
    document.querySelector('#scene-insp .builtin-hdr button:last-child').click();
    await pause();
    check(ue('members').textContent.includes('fieldOfView'),'component tab');
    const before_read=fixture_calls.length;
    const head_index=ue_items.findIndex(r=>r.name==='head');
    const field_button=ue('members').children[head_index].querySelector('button');
    check(field_button.textContent==='Read field','field action');
    field_button.click();
    await pause();
    await ue_evaluate(head_index);
    const reads=fixture_calls.slice(before_read);
    check(reads.some(([url])=>url.includes('object/info'))&&!reads.some(([url])=>url.includes('invoke')),'field never invoked');
    check(ue('members').children[head_index].textContent.includes('Inspect'),'reference field');
    ue('filter').value='nearClip';
    ue_render();
    check(ue('members').childElementCount===1,'member filter');
    ue('filter').value='';
    ue_close();
    check(!ue('chips').childElementCount,'close all');
    ue_editor.value='print(1)';
    ue_sync();
    await ue_compile();
    check(fixture_calls.some(([url])=>url.endsWith('lua/exec')),'console');
    ue_reset();
    await ue_search(type_for_test());
    function type_for_test(){return {name:'Player',ns:'Game',a:'Assembly-CSharp.dll'}}
    check(ue('results').textContent.includes('Player'),'object search');
    document.querySelector('#pnl-scene .back-pane').click();
    fixture_id('sceneSearch').value='Player';
    filter_scene();
    check(document.querySelectorAll('[data-go]').length===1,'filter');
    fixture_id('sceneSearch').value='';
    filter_scene();
    click('btn-live-sync');
    await pause();
    check(live_sync_active,'live');
    click('btn-live-sync');
    await open_dump();
    check(fixture_id('dumpModal').classList.contains('open'),'dump dialog');
    await dump_cancel();
    close_dump();
    check(fixture_calls.some(([url])=>url.endsWith('dump/cancel')),'dump cancel');
    document.querySelector('.export summary').click();
    check(export_menu.open,'export menu');
    toggle_sidebar(true);
    await pause();
    document.querySelector('#tree-root .tree-nc').click();
    await pause();
    check(fixture_id('tree-root').textContent.includes('Player'),'assembly');
    fixture_id('tree-q').value='Player';
    await tree_filter_apply();
    check(fixture_id('tree-root').textContent.includes('Player'),'class page');
    side_tab('search');
    fixture_id('msearch-q').value='Player';
    await ms_run();
    check(fixture_id('msearch-list').textContent.includes('Player'),'symbol search');
    const class_request_start=fixture_calls.length;
    ms_open(0);
    await pause();
    check(fixture_id('pnl-code').textContent.includes('speed'),'class');
    check(getComputedStyle(fixture_id('class_source')).whiteSpace==='pre'&&getComputedStyle(document.querySelector('#class_source span')).display==='inline','class formatting');
    check(innerWidth<=860||fixture_id('app-sidebar').offsetWidth>0,'pinned assemblies');
    check(!fixture_calls.slice(class_request_start).some(([url])=>url.startsWith('/api/instances?')),'class does not prefetch instances');
    switch_tab('inst');
    await pause();
    check(fixture_id('inst-list').textContent.includes('A01'),'instances');
    open_controller('0xA01');
    await pause();
    check(fixture_id('ctrl-insp').textContent.includes('speed'),'inspector');
  }
  for(const tab of main_tabs){
    const id=tab.id.slice(4);
    if(target!=='all'&&target!==id)continue;
    tab.click();
    await pause();
    const pnl=fixture_id('pnl-'+id);
    check(tab.offsetWidth&&pnl.offsetWidth&&tab.getAttribute('aria-selected')==='true'&&document.querySelectorAll('.panel.active').length===1&&document.documentElement.scrollWidth<=innerWidth,'tab '+id);
    if(target!=='all')continue;
    if(id==='settings'){
      const form=fixture_id('ui_preferences');
      form.elements.font.value='mono';
      form.elements.size.value='16';
      form.elements.icons.checked=false;
      form.onchange();
      check(getComputedStyle(form).fontSize==='16px'&&getComputedStyle(form).fontFamily.includes('Consolas'),'font and size');
      check(!document.querySelector('#inspector_home .dn_icon').getBoundingClientRect().width,'icons off');
      form.querySelector('button').click();
      check(getComputedStyle(form).fontSize==='13px'&&[...document.querySelectorAll('#inspector_home .dn_icon')].some(el=>el.getBoundingClientRect().width===16&&getComputedStyle(el).backgroundImage.includes('data:image/png')),'restore preferences');
    }
    if(id==='ctrl'){
      const names=['field','property','method'].map(k=>document.querySelector('#insp-list .k-'+k));
      check(names.every(Boolean)&&new Set(names.map(x=>getComputedStyle(x).color)).size===3,'inspector colors');
    }
    if(id==='lua'){
      check(fixture_id('lua-editor').value.includes('camera'),'editor');
      for(const name of ['zips','autorun','gfiles','tasks','files']){
        click('ws-stab-'+name);
        await pause();
        check(fixture_id('ws-'+name+'-pane').style.display==='flex',name);
      }
      check(ws_icon('a.LUA').includes('data-kind="lua"')&&ws_icon('b.txt').includes('data-kind="text"'),'file icons');
      const result=ws_dialog({title:'Test',input:'draft'});
      await pause();
      document.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape'}));
      check(!(await result).ok,'dialog escape');
    }
    if(id==='calls'){
      calls_items=Array.from({length:4000},(_,i)=>({m:2,t:i,c:'Player',f:'Update',a:'1, true'}));
      calls_render();
      check(document.querySelectorAll('.calls-row').length<65&&fixture_id('calls-log').textContent.includes('Update'),'virtual calls');
      const demo={s:1,t:10,m:2,c:'Game.Player',owner:'Game.Player',assembly:'Assembly-CSharp.dll',f:'SetLabel',i:'0xA01',
        schema:[{type:'System.Int32',editor:'int',size:4},{type:'System.String',editor:'string'}],
        a:'2, "one,two"',values:['2','"one,two"']};
      calls_items=[{...demo,th:42},{...demo,f:'HideMe',s:2,th:19}];
      fixture_id('calls-latest').checked=true;
      check(calls_visible().length===1&&calls_visible()[0].s===2,'last per method');
      fixture_id('calls-filter').value='thread 42';
      check(calls_visible().length===1,'thread filter uses existing metadata');
      fixture_id('calls-latest').checked=false;
      fixture_id('calls-filter').value='SetLabel';
      calls_render();
      check(calls_visible().length===1,'filtered log view');
      document.querySelector('#calls-log .cr-f').click();
      const detail=fixture_id('calls-detail');
      check(detail.open&&detail.textContent.includes('one,two')&&detail.textContent.includes('Thread 42'),'captured arguments');
      detail.close();
      calls_time_origin=demo.t-5000;
      calls_render();
      check(document.querySelector('.calls-row .cr-t').textContent==='5.00','filtered call time uses the session origin');
      calls_time_origin=null;
      const createURL=URL.createObjectURL,originalClick=HTMLAnchorElement.prototype.click;
      let saved;
      URL.createObjectURL=b=>{saved=b;return 'blob:test'};
      HTMLAnchorElement.prototype.click=function(){};
      calls_download();
      URL.createObjectURL=createURL;HTMLAnchorElement.prototype.click=originalClick;
      const exported=JSON.parse(await saved.text());
      check(exported.length===1&&exported[0].method==='SetLabel','filtered download');
      const code=calls_script(demo,demo.values,demo.i);
      check(code.includes('Game.Player')&&code.includes('Assembly-CSharp.dll')&&code.includes('System.Int32,System.String')&&code.includes('method(2, "one,two")'),'typed script');
      const originalConfirm=window.confirm;
      await ws_on_show();
      const before=ws.buf['main.lua'];
      ws.buf['main.lua']={text:'-- working draft',dirty:true};
      const failCopy={writeText:async()=>{throw Error('disabled')}};
      window.confirm=()=>false;
      await calls_copy(code,failCopy);
      check(ws.buf['main.lua'].text==='-- working draft','decline keeps draft');
      window.confirm=()=>true;
      await calls_copy(code,failCopy);
      check(ws.buf['main.lua'].text==='-- working draft\n\n'+code+'\n'&&ws.buf['main.lua'].dirty,'append keeps draft');
      window.confirm=originalConfirm;
      ws.buf['main.lua']=before;
      ws_render_editor();
      switch_tab('calls');
      let refused=false;
      try{calls_script(demo,['2); error(1)',null],demo.i)}catch{refused=true}
      check(refused,'reject invalid arguments');
      const actions=document.querySelectorAll('#calls-log .call-actions button');
      actions[2].click();await pause();
      const dlg=document.querySelector('dialog.call-editor[open]');
      check(dlg.open&&dlg.querySelectorAll('input').length===3,'receiver and argument editors');
      dlg.querySelector('button').click();await pause();
      check(!!dlg.querySelector('select'),'live instance picker');
      const number=dlg.querySelectorAll('input')[1];number.value='7';number.oninput();
      const invoke=[...dlg.querySelectorAll('button')].find(x=>x.textContent==='Invoke once');
      invoke.click();await pause();
      check(fixture_calls.some(([u,opt])=>u==='/api/lua/exec'&&JSON.parse(opt.body).code.includes('method(7,')),'edited recall request');
      dlg.close();await pause();
      actions[1].click();await pause();
      const invokeDialog=document.querySelector('dialog.call-editor[open]');
      [...invokeDialog.querySelectorAll('button')].find(x=>x.textContent==='Invoke once').click();await pause();
      check(fixture_calls.some(([u,opt])=>u==='/api/lua/exec'&&JSON.parse(opt.body).code===code),'original recall');
      invokeDialog.close();await pause();
      fixture_id('calls-filter').value='';
      document.querySelector('.ignore_method').click();await pause();check(!calls_items.length,'remove ignored history');
      check(fixture_calls.some(([url])=>url.includes('/calls/ignore')),'ignore');
    }
    if(id==='signal'){
      click('signal-lock');
      check(signal_stage.classList.contains('signal-locked'),'lock');
      const center=signal_pointer_position({clientX:0,clientY:0});
      check(center.x===0.5&&center.y===0.5,'lock center');
      click('signal-lock');
      check(!signal_stage.classList.contains('signal-locked'),'unlock');
    }
  }
  console.log('DONE '+innerWidth+' '+target);
}
exercise().catch(e=>console.log('FAIL '+e.message+' '+e.stack));
