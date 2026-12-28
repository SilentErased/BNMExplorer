const fs=require('node:fs');
const assert=require('node:assert/strict');
const vm=require('node:vm');
const source=fs.readFileSync('BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp','utf8');
const start=source.indexOf('let rewind_files=');
const end=source.indexOf('async function download_dump(){',start);
assert(start>=0&&end>start);
class Element {
  constructor(){this.value='';this.selectedIndex=-1;this.textContent='';this.children=[];this.open=false;this.files=[];this.style={};this.attributes={};}
  setAttribute(name,value){this.attributes[name]=value;}
  removeAttribute(name){if(name==='value')this.value=undefined;}
  replaceChildren(){this.children=[];this.selectedIndex=-1;this.value='';}
  appendChild(option){this.children.push(option);}
  querySelectorAll(){return [];}
  showModal(){this.open=true;}
  close(){this.open=false;}
}
const elements=Object.fromEntries(['panel','automatic','manual','manual-fields','auto-description','filter','files','status','preview','recovery-status','start','cancel','title','apk','binary','metadata','unity','assembly','type-filter','mode','progress','progress-label','cache-status','cache-download','reuse'].map(n=>['rewind-'+n,new Element()]));
let worker,confirm_cancel=true,shared_port;
class SharedWorker{
  constructor(){
    shared_port=this.port={start(){},close(){this.closed=true;},postMessage(message){if(message.kind==='attach')void this.onmessage({data:{kind:'unsupported'}});}};
  }
}
class Worker{
  constructor(){worker=this;}
  postMessage(message){
    this.message=message;
    if(message.kind==='attach')void this.onmessage({data:{kind:'idle'}});
    if(message.kind==='cancel')void this.onmessage({data:{kind:'cancelled'}});
  }
  terminate(){this.terminated=true;}
}
const context=vm.createContext({Blob,DataView,TextDecoder,Uint8Array,DecompressionStream,Worker,SharedWorker,confirm:()=>confirm_cancel,fetch:async()=>({ok:true,json:async()=>({enabled:true})}),document:{getElementById:id=>elements[id],createElement:()=>new Element()}});
vm.runInContext(source.slice(start,end),context);
function zip(path,text,size_override){
  const name=Buffer.from(path),data=Buffer.from(text),local=Buffer.alloc(30),central=Buffer.alloc(46),end=Buffer.alloc(22);
  let crc=0xffffffff;
  for(const byte of data){
    crc^=byte;
    for(let i=0;i<8;i++)crc=crc&1?(crc>>>1)^0xedb88320:crc>>>1;
  }
  local.writeUInt32LE(~crc>>>0,14);central.writeUInt32LE(~crc>>>0,16);
  local.writeUInt32LE(0x04034b50);local.writeUInt32LE(data.length,18);local.writeUInt32LE(data.length,22);local.writeUInt16LE(name.length,26);
  central.writeUInt32LE(0x02014b50);central.writeUInt32LE(data.length,20);central.writeUInt32LE(size_override??data.length,24);central.writeUInt16LE(name.length,28);
  end.writeUInt32LE(0x06054b50);end.writeUInt16LE(1,8);end.writeUInt16LE(1,10);end.writeUInt32LE(central.length+name.length,12);end.writeUInt32LE(local.length+name.length+data.length,16);
  return new Blob([local,name,data,central,name,end]);
}
const file=(name,text,size=16)=>({name,size,webkitRelativePath:'src/'+name,text:()=>Promise.resolve(text)});
(async()=>{
  context.open_rewind_dump();await new Promise(resolve=>setImmediate(resolve));assert(elements['rewind-panel'].open);assert.equal(elements['rewind-start'].disabled,false);assert(shared_port.closed);assert(worker);
  context.rewind_load_files({files:[file('Example.cs','<script>not executable</script>'),file('ignored.dll','no'),file('recovery-report.tsv','gaps')]});
  assert.equal(elements['rewind-files'].children.length,2);
  elements['rewind-filter'].value='example';context.rewind_filter_files();
  assert.equal(elements['rewind-files'].children.length,1);
  elements['rewind-files'].selectedIndex=0;elements['rewind-files'].value='0';await context.rewind_open_selected();
  assert.equal(elements['rewind-preview'].value,'<script>not executable</script>');
  let release;
  context.rewind_load_files({files:[{...file('Slow.cs',''),text:()=>new Promise(resolve=>{release=resolve;})}]});
  elements['rewind-filter'].value='';context.rewind_filter_files();elements['rewind-files'].value='0';elements['rewind-files'].selectedIndex=0;
  const pending=context.rewind_open_selected();context.close_rewind_dump();release('stale');await pending;
  assert.equal(elements['rewind-preview'].value,'');assert(!elements['rewind-panel'].open);
  context.rewind_load_files({files:[file('Huge.cs','bad',3*1024*1024)]});elements['rewind-files'].value='0';elements['rewind-files'].selectedIndex=0;await context.rewind_open_selected();
  assert.match(elements['rewind-status'].textContent,/2 MiB/);assert.equal(elements['rewind-preview'].value,'');
  context.rewind_progress('Methods',7,10);assert.equal(elements['rewind-progress'].value,70);assert.match(elements['rewind-progress-label'].textContent,/70%/);
  context.rewind_progress('Methods',0,0);assert.equal(elements['rewind-progress'].value,undefined);
  context.rewind_progress('Methods',11,10);assert.equal(elements['rewind-progress'].value,undefined);
  context.rewind_progress('Methods',0,10);assert.equal(elements['rewind-progress'].value,0);
  const identifiers=['\u0129','\u012a','\u012b'].map(c=>c.repeat(15)).join(' ');
  assert(context.rewind_identifier_warning(identifiers));
  assert.equal(context.rewind_identifier_warning(identifiers,identifiers),'');
  assert.equal(context.rewind_identifier_warning('public int Größe;'),'');
  const broken=new Uint8Array(await zip('src/Example.cs','safe').arrayBuffer());
  broken[44]^=1;
  const corrupt=await context.rewind_zip_files(new Blob([broken]));
  await assert.rejects(corrupt[0].text(),/checksum/);
  broken[30]^=1;
  const renamed=await context.rewind_zip_files(new Blob([broken]));
  await assert.rejects(renamed[0].text(),/path mismatch/);
  const bytes=zip('src/Assembly-CSharp/Example.cs','safe <script>');
  const entries=await context.rewind_zip_files(bytes);assert.equal(entries.length,1);assert.equal(await entries[0].text(),'safe <script>');
  await assert.rejects(context.rewind_zip_files(zip('../Example.cs','bad')),/Unsafe/);
  await assert.rejects(context.rewind_zip_files(zip('/Example.cs','bad')),/Unsafe/);
  await assert.rejects(context.rewind_zip_files(zip('C:\\Example.cs','bad')),/Unsafe/);
  const huge=await context.rewind_zip_files(zip('Example.cs','bad',3*1024*1024));
  await assert.rejects(huge[0].text(),/2 MiB/);
  assert.equal(elements['rewind-manual-fields'].style.display,'none');
  context.rewind_set_input_mode('manual',false);
  assert.equal(elements['rewind-manual-fields'].style.display,'grid');
  elements['rewind-apk'].files=[new Blob(['APK'])];
  elements['rewind-assembly'].value='Assembly-CSharp';elements['rewind-mode'].value='full';
  await context.start_rewind_recovery();assert(worker.message.input.apk instanceof Blob);assert.equal(worker.message.input.unity,'');
  for(const phase of ['signatures 1/22 · fingerprints_0','role_census_1','role_census_2']){
    await worker.onmessage({data:{kind:'progress',phase,done:64,total:128,message:phase}});
    assert.equal(elements['rewind-progress'].value,50);
    assert.match(elements['rewind-progress-label'].textContent,/50% \(64 \/ 128\)/);
    assert(elements['rewind-progress-label'].textContent.startsWith(phase));
  }
  const stale=worker;confirm_cancel=false;context.cancel_rewind_recovery();assert.equal(worker.message.kind,'start');
  context.close_rewind_dump();assert.equal(worker.message.kind,'start');
  context.open_rewind_dump();assert.equal(worker.message.kind,'start');
  confirm_cancel=true;context.cancel_rewind_recovery();assert.equal(worker.message.kind,'cancel');
  await stale.onmessage({data:{kind:'progress',phase:'Methods',done:1,total:2,message:'stale progress'}});
  assert.equal(elements['rewind-recovery-status'].textContent,'Recovery cancelled.');
  const record={blob:bytes,key:'example',label:'Example APK',assembly:'Assembly-CSharp',mode:'full',created:Date.now()};
  context.rewind_cache_request=async action=>action==='get'?record:undefined;
  await context.rewind_restore_cache();
  assert.match(elements['rewind-cache-status'].textContent,/Example APK.*cached/);
  assert.equal(elements['rewind-files'].children.length,1);
  elements['rewind-reuse'].checked=true;
  let downloaded;
  context.rewind_download=blob=>{downloaded=blob;};
  await context.start_rewind_recovery();assert.equal(worker.message.input.knownKey,'example');
  await worker.onmessage({data:{kind:'completed',record,reused:true,saved:true}});
  assert.equal(downloaded,bytes);assert.match(elements['rewind-recovery-status'].textContent,/No reanalysis/);
  await context.start_rewind_recovery();
  await worker.onmessage({data:{kind:'error',message:'Cached result unavailable. Retry with Reuse cache disabled.'}});
  assert.match(elements['rewind-recovery-status'].textContent,/Retry/);
  await context.rewind_clear_cache();assert.equal(elements['rewind-files'].children.length,0);
  elements['rewind-apk'].files=[];elements['rewind-binary'].files=[];elements['rewind-metadata'].files=[];
  context.rewind_set_input_mode('automatic',false);
  assert.equal(elements['rewind-manual-fields'].style.display,'none');
  elements['rewind-apk'].files=[new Blob(['stale'])];
  context.fetch=async()=>({ok:true,json:async()=>({enabled:true,auto_input:true,generation:'0123456789abcdef0123456789abcdef',unity:'2021.3.21f1'})});
  await context.rewind_check_engine();assert.match(elements['rewind-recovery-status'].textContent,/no files required/);
  await context.start_rewind_recovery();assert.equal(worker.message.input.registered,'0123456789abcdef0123456789abcdef');assert.equal(worker.message.input.unity,'2021.3.21f1');assert.equal(worker.message.input.apk,undefined);
  assert.equal(worker.message.settings.input_generation,worker.message.input.registered);
  context.cancel_rewind_recovery();
  context.fetch=async()=>({ok:true,json:async()=>({enabled:true,auto_input:false,auto_reason:'package_path_unavailable'})});
  await context.rewind_check_engine();await context.start_rewind_recovery();
  assert.match(elements['rewind-recovery-status'].textContent,/Automatic input unavailable.*Installed application path/);

  process.stdout.write('Rewind local preview, progress, stale worker, ZIP bounds, cache restore checks passed\n');
})().catch(error=>{console.error(error);process.exitCode=1;});
