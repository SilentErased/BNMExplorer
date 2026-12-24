const ports=new Set();
const can_spawn_worker=typeof Worker==='function';
let engine=null,active=null,last_progress=null,terminal=null,revision=0,persisted=false,storage_checked=false,finishing=false,cancelling=false;
const session_db=()=>new Promise((resolve,reject)=>{
  const request=indexedDB.open('bnmexplorer_rewind',1);
  request.onupgradeneeded=()=>request.result.createObjectStore('recovery');
  request.onsuccess=()=>resolve(request.result);
  request.onerror=()=>reject(request.error);
  request.onblocked=()=>reject(Error('Local session database blocked'));
});
async function session_transaction(mode,operation){
  const db=await session_db();
  try{
    return await new Promise((resolve,reject)=>{
      const tx=db.transaction('recovery',mode),store=tx.objectStore('recovery'),request=operation(store);
      tx.oncomplete=()=>resolve(request?.result);
      tx.onerror=tx.onabort=()=>reject(tx.error||request?.error||Error('Local session transaction failed'));
    });
  }finally{db.close();}
}
let write_queue=Promise.resolve();
function session_write(operation){
  const next=write_queue.then(()=>session_transaction('readwrite',operation));
  write_queue=next.catch(()=>{});
  return next;
}
function checkpoint_key(job,part){return 'checkpoint:'+job.id+':'+part;}
function clear_checkpoint(store,job){
  if(!job?.id)return;
  store.delete(checkpoint_key(job,'meta'));
  for(let i=0;i<128;i++)store.delete(checkpoint_key(job,i));
}
async function load_checkpoint(job){
  if(!job?.id)return null;
  try{
    const meta=await session_transaction('readonly',store=>store.get(checkpoint_key(job,'meta')));
    if(!meta||!Number.isInteger(meta.count)||meta.count<2||meta.count>128)return null;
    const parts=await Promise.all(Array.from({length:meta.count},(_,i)=>session_transaction('readonly',store=>store.get(checkpoint_key(job,i)))));
    return {...meta,parts};
  }catch{return null;}
}
function session_send(port,data){try{port.postMessage(data);}catch{ports.delete(port);}}
function session_broadcast(data){for(const port of ports)session_send(port,data);}
function session_state(port){
  if(active){
    session_send(port,{kind:'running',settings:active.settings,persisted,storage_checked,finishing,progress:last_progress});
  }else if(terminal)session_send(port,terminal);
  else session_send(port,{kind:'idle'});
}
function session_stop(){
  ++revision;
  if(engine)engine.terminate();
  engine=null;
  finishing=false;
  active=null;
  last_progress=null;
}
async function session_finish(data,run){
  if(run!==revision||!active||finishing)return;
  finishing=true;
  for(const port of ports)session_state(port);
  const settings=active.settings;
  let record=null;
  try{
    if(data.kind==='result'){
      record={...settings,blob:data.bytes instanceof Blob?data.bytes:new Blob([data.bytes],{type:'application/zip'}),label:data.label||settings.label,key:data.key||'',created:Date.now()};
    }else if(data.kind==='cache_hit'){
      const cached=await session_transaction('readonly',store=>store.get('latest'));
      if(run!==revision)return;
      if(!cached||cached.key!==data.key||!(cached.blob instanceof Blob))throw Error('Cached result unavailable. Retry with Reuse cache disabled.');
      record=cached;
    }
    await session_write(store=>{
      if(record&&data.kind==='result')store.put(record,'latest');
      clear_checkpoint(store,active);
      return store.delete('active');
    });
    if(run!==revision)return;
    session_stop();
    terminal=record?{kind:'completed',record,reused:data.kind==='cache_hit',saved:true}:{kind:'error',message:data.message};
    session_broadcast(terminal);
  }catch(error){
    if(run!==revision)return;
    try{await session_write(store=>{clear_checkpoint(store,active);return store.delete('active');});}catch{}
    if(run!==revision)return;
    session_stop();
    terminal=record?{kind:'completed',record,reused:data.kind==='cache_hit',saved:false,message:String(error?.message||error)}:{kind:'error',message:data.message||String(error?.message||error)};
    session_broadcast(terminal);
  }
}
async function session_run(job,resumed=false){
  if(active)return;
  active=job.id?job:{...job,id:String(Date.now())+":"+Math.random().toString(36).slice(2)};
  job=active;
  terminal=null;
  persisted=resumed;storage_checked=resumed;
  last_progress={kind:'progress',phase:'setup',message:resumed?'Reconnecting to saved input…':'Preparing input…'};
  const run=++revision;
  for(const port of ports)session_state(port);
  if(!resumed){
    try{
      await session_write(store=>store.put(job,'active'));
      if(run!==revision)return;
      persisted=true;
    }catch{persisted=false;}
    storage_checked=true;
  }
  if(run!==revision)return;
  for(const port of ports)session_state(port);
  try{
    engine=new Worker(new URL('./worker.js',import.meta.url),{type:'module'});
    engine.onmessage=({data})=>{
      if(run!==revision)return;
      if(data.kind==='progress'){
        last_progress=data;
        session_broadcast(data);
      }else if(data.kind==='input_ready'&&data.input?.binary instanceof Blob&&data.input?.metadata instanceof Blob&&!finishing){
        const {registered,apk,binary,metadata,...options}=active.input;
        active={...active,input:{...options,input:data.input,hashes:data.hashes}};
        const saved=active;
        void session_write(store=>store.put(saved,'active')).then(()=>{
          if(run!==revision||active!==saved)return;
          persisted=true;storage_checked=true;
          for(const port of ports)session_state(port);
        }).catch(()=>{});
      }else if(data.kind==='checkpoint_reset'&&!finishing){
        const current=active;
        void session_write(store=>{clear_checkpoint(store,current);return store.delete(checkpoint_key(current,'meta'));}).catch(()=>{});
      }else if(data.kind==='checkpoint_meta'&&!finishing){
        const current=active;
        void session_write(store=>{clear_checkpoint(store,current);return store.put(data.meta,checkpoint_key(current,'meta'));}).catch(()=>{});
      }else if(data.kind==='checkpoint_part'&&!finishing&&Number.isInteger(data.index)&&data.index>=0&&data.index<128&&data.part?.bytes instanceof Blob){
        const current=active;
        void session_write(store=>store.put(data.part,checkpoint_key(current,data.index))).catch(()=>{});
      }else if(['result','cache_hit','error'].includes(data.kind))void session_finish(data,run);
    };
    engine.onerror=event=>void session_finish({kind:'error',message:event.message||'Analysis worker failed'},run);
    engine.onmessageerror=()=>void session_finish({kind:'error',message:'Analysis worker transfer failed'},run);
    const checkpoint=resumed?await load_checkpoint(job):null;
    if(run!==revision)return;
    engine.postMessage(checkpoint?{...job.input,checkpoint}:job.input);
  }catch(error){void session_finish({kind:'error',message:String(error?.message||error)},run);}
}
const session_ready=(async()=>{
  if(!can_spawn_worker)return;
  try{
    const job=await session_transaction('readonly',store=>store.get('active'));
    if(job?.input&&job?.settings)void session_run(job,true);
  }catch{}
})();
async function session_message(port,data){
  await session_ready;
  if(!can_spawn_worker){if(data.kind==='attach')session_send(port,{kind:'unsupported'});return;}
  if(data.kind==='attach'){ports.add(port);session_state(port);return;}
  if(data.kind==='detach'){ports.delete(port);return;}
  if(data.kind==='start'){
    if(active||cancelling){session_state(port);return;}
    if(data.input&&data.settings)void session_run({input:data.input,settings:data.settings});
    return;
  }
  if(data.kind==='cancel'){
    if(!active||finishing){session_state(port);return;}
    cancelling=true;
    const cancelled_job=active;
    session_stop();
    terminal={kind:'cancelled'};
    try{await session_write(store=>{clear_checkpoint(store,cancelled_job);return store.delete('active');});}catch{}
    cancelling=false;
    if(!active&&terminal?.kind==='cancelled')session_broadcast(terminal);
    return;
  }
  if(data.kind==='clear'&&terminal?.kind==='completed')terminal=null;
  if(data.kind==='ack'&&terminal?.kind==='completed'&&terminal.record.key===data.key&&terminal.record.created===data.created)terminal=null;
}
function session_attach(port){
  ports.add(port);
  port.onmessage=({data})=>void session_message(port,data||{});
  if(typeof port.start==='function')port.start();
}
if('onconnect' in self)self.onconnect=event=>session_attach(event.ports[0]);
else session_attach(self);
