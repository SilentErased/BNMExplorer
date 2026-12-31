import {dotnet} from './_framework/dotnet.js';
import {read_apk_metadata,read_apk,read_local,read_registered} from './apk.js';
import {worker_count,combine_summary,join_archives,source_plan,aggregate_progress} from './parallel.js';

const checkpoint_version=11;
let pending_batch=null;
function request_batch(){
  return new Promise((resolve,reject)=>{
    if(pending_batch)return reject(Error('Batch request already pending'));
    pending_batch=resolve;
    self.postMessage({kind:'request_batch'});
  });
}
async function helper_store(key,value){
  if(typeof indexedDB==='undefined'||value?.length>4194304)return '';
  return new Promise(resolve=>{
    let db,expired=false;
    const finish=result=>{expired=true;clearTimeout(timer);db?.close();resolve(result);};
    const timer=setTimeout(()=>finish(''),2500);
    const open=indexedDB.open('bnmexplorer_rewind',1);
    open.onupgradeneeded=()=>open.result.createObjectStore('recovery');
    open.onblocked=open.onerror=()=>finish('');
    open.onsuccess=()=>{
      db=open.result;
      if(expired){db.close();return;}
      try{
        const tx=db.transaction('recovery',value===undefined?'readonly':'readwrite');
        const store=tx.objectStore('recovery');
        const op=store.get('runtime_helpers');
        let hit='';
        op.onsuccess=()=>{
          const entries=Array.isArray(op.result)?op.result:[op.result];
          const valid=entries.filter(item=>typeof item?.key==='string'&&typeof item.value==='string'&&item.value.length<=4194304);
          if(value===undefined)hit=valid.find(item=>item.key===key)?.value||'';
          else store.put([{key,value},...valid.filter(item=>item.key!==key)].slice(0,6),'runtime_helpers');
        };
        tx.oncomplete=()=>finish(hit);
        tx.onerror=tx.onabort=()=>finish('');
      }catch{finish('');}
    };
  }).catch(()=>'');
}

function batch_queue(snapshot,totals,saved){
  const plan=JSON.parse(snapshot).recovery_plan;
  if(!Array.isArray(plan)||plan.length!==totals.length||plan.some((g,i)=>!Array.isArray(g)||g.length!==totals[i]))throw Error('Invalid batch plan');
  const pending=new Set(plan.flat()),total=totals.reduce((a,b)=>a+b,0);
  if(pending.size!==total)throw Error('Overlapping batch plan');
  const groups=plan.map(()=>[]),closed=plan.map(()=>false),stolen=plan.map(()=>0);
  for(let i=0;i<plan.length;i++){
    const part=saved?.[i];
    if(!part)continue;
    const ids=part.summary.assigned_ids;
    if(!Array.isArray(ids)||ids.length!==(part.summary.ordinary_methods||0)+(part.summary.generic_shared||0))throw Error('Invalid saved batch');
    for(const id of ids)if(!pending.delete(id))throw Error('Invalid saved method ownership');
    groups[i]=ids;closed[i]=true;
  }
  const lanes=plan.map(g=>g.filter(id=>pending.has(id)).reverse());
  let left=pending.size;
  function take(index){
    if(closed[index])throw Error('Batch requested after completion');
    let donor=index;
    if(!lanes[index].length)for(let i=0;i<lanes.length;i++)if(lanes[i].length>lanes[donor].length)donor=i;
    const size=Math.max(1,Math.min(32,Math.ceil(left/(totals.length*12))));
    const batch=lanes[donor].splice(-size).reverse();
    if(!batch.length)closed[index]=true;
    if(donor!==index)stolen[index]+=batch.length;
    groups[index].push(...batch);
    left-=batch.length;
    return batch;
  }
  return {total,groups,closed,stolen,take};
}
let busy=false,last_update=0,last_phase='',runtime_api=null,identity=null,summary=null,report='',launched=false;
const progress=message=>self.postMessage({kind:'progress',message,phase:'setup'});
function notify(phase,message,done,total){
  const now=performance.now();
  if(phase===last_phase&&done!==0&&done!==total&&now-last_update<120)return;
  last_phase=phase;last_update=now;
  self.postMessage({kind:'progress',message,phase,done,total});
}

async function read_input(data){
  if(data.input){
    const [binary,metadata]=await Promise.all([data.input.binary.arrayBuffer(),data.input.metadata.arrayBuffer()]);
    return {binary:new Uint8Array(binary),metadata:new Uint8Array(metadata),versionHead:data.input.versionHead};
  }
  if(data.apk)return read_apk(data.apk,(...args)=>notify('apk',...args));
  if(data.registered)return read_registered(data.registered,(...args)=>notify('registered_input',...args));
  const [binary,metadata]=await Promise.all([read_local(data.binary,256*1024*1024),read_local(data.metadata,64*1024*1024)]);
  return {binary,metadata,versionHead:new Uint8Array(0)};
}

async function fingerprint(bytes){
  if(!self.crypto?.subtle)return '';
  const digest=new Uint8Array(await crypto.subtle.digest('SHA-256',bytes));
  return Array.from(digest,x=>x.toString(16).padStart(2,'0')).join('').toUpperCase();
}

async function init_engine(resources){
  if(runtime_api)return runtime_api;
  dotnet.withResourceLoader((type,name,url,hash)=>{
    if(!url||type==='dotnetjs'||!name.endsWith('.wasm'))return;
    if(resources.has(name))return Promise.resolve(new Response(resources.get(name)));
    return fetch(url,hash?{integrity:hash}:{}).then(async response=>{
      if(!response.ok)throw Error('Runtime download failed: '+name);
      const blob=await response.blob();
      resources.set(name,blob);
      return new Response(blob);
    });
  });
  const runtime=await dotnet.create();
  runtime.setModuleImports('rewind_host',{
    progress,request_batch,
    read_helpers:key=>helper_store(key),
    save_helpers:(key,value)=>helper_store(key,value),
    method_start:(method_id,done,total)=>self.postMessage({kind:'progress',phase:'recover_methods',method_id,done,total}),
    progress_detail:(name,done,total)=>notify(name,name.replaceAll('_',' ')+' · '+done+'/'+total,done,total),
    identity:(key,label)=>{identity={key,label};},
    collect:(json,text)=>{summary=JSON.parse(json);report=text;},
    launch:(count,binary_hash,metadata_hash,method_shards,snapshot,recovery_totals)=>{
      launched=true;
      self.postMessage({kind:'launch',dynamic:method_shards,count,hashes:[binary_hash,metadata_hash],resources,method_shards,snapshot,recovery_totals:JSON.parse(recovery_totals),...identity});
    }
  });
  runtime_api=(await runtime.getAssemblyExports(runtime.getConfig().mainAssemblyName)).Rewind.Web.BrowserRecovery;
  return runtime_api;
}

async function peer_command(data){
  summary=null;report='';identity=null;launched=false;
  const api=await init_engine(data.resources||new Map());
  if(data.command==='list_assemblies'){
    const metadata=data.apk?await read_apk_metadata(data.apk):await read_local(data.metadata,64*1024*1024);
    self.postMessage({kind:'assemblies',names:JSON.parse(api.list_assemblies(metadata))});
  }else if(data.command==='recover'){
    const input=await read_input(data);
    const {assembly='Assembly-CSharp',typeFilter='',unity='',mode='full',knownKey='',count=1,index=0,hashes=['','']}=data;
    const length=await api.Recover(input.binary,input.metadata,input.versionHead,unity,assembly,typeFilter,mode,knownKey,count,index,...hashes,data.snapshot||'');
    const bytes=length?api.take_output():new Uint8Array();
    if(!bytes.length&&identity?.key===knownKey){self.postMessage({kind:'cache_hit',...identity});return;}
    self.postMessage({kind:index||launched||(data.snapshot&&count>1)?'part':'result',summary,report,bytes,...identity},[bytes.buffer]);
  }else if(data.command==='merge'){
    api.start_merge(data.parts[0].bytes);
    for(let i=1;i<data.parts.length;i++)api.add_shard(i,data.parts[i].bytes,JSON.stringify(data.parts[i].summary.emitted_tokens));
    const bytes=api.finish_merge(data.parts.length,JSON.stringify(data.parts[0].summary.emitted_tokens));
    self.postMessage({kind:'merged',bytes},[bytes.buffer]);
  }else if(data.command==='source'){
    const bytes=api.source_shard(new Uint8Array(await data.assemblies.arrayBuffer()),JSON.stringify(data.tasks),data.typeFilter||'',data.mode||'full');
    self.postMessage({kind:'source',summary,bytes},[bytes.buffer]);
  }else if(data.command==='reports'){
    const bytes=api.finish_reports(data.summary,data.report);
    self.postMessage({kind:'reports',bytes},[bytes.buffer]);
  }else throw Error('Unknown recovery command');
}

function open_peer(on_progress,on_launch,on_batch){
  const worker=new Worker(import.meta.url,{type:'module'});
  let pending=null;
  function failed(error){if(pending){pending.reject(error);pending=null;}}
  worker.onerror=event=>failed(Error(event.message||'Worker failed'));
  worker.onmessageerror=()=>failed(Error('Worker transfer failed'));
  worker.onmessage=({data})=>{
    if(data.kind==='request_batch'){
      try{worker.postMessage({command:'batch',ids:on_batch()});}catch(error){failed(error);}
      return;
    }
    if(data.kind==='progress'){try{on_progress(data);}catch(error){failed(error);}return;}
    if(data.kind==='launch'){try{on_launch(data);}catch(error){failed(error);}return;}
    if(data.kind==='error'){failed(Error(data.message));return;}
    if(pending){const resolve=pending.resolve;pending=null;resolve(data);}
  };
  return {
    run(data,transfer=[]){return new Promise((resolve,reject)=>{if(pending){reject(Error('Worker already running'));return;}pending={resolve,reject};try{worker.postMessage(data,transfer);}catch(error){failed(error);}});},
    close(){worker.terminate();failed(Error('Worker stopped'));}
  };
}

async function recover(data){
  const start=performance.now();
  let shared=data.input,hashes=data.hashes;
  if(!shared||!hashes){
    const input=await read_input(data);
    hashes=await Promise.all([fingerprint(input.binary),fingerprint(input.metadata)]);
    shared??={binary:data.binary instanceof Blob?data.binary:new Blob([input.binary]),metadata:data.metadata instanceof Blob?data.metadata:new Blob([input.metadata]),versionHead:input.versionHead};
    self.postMessage({kind:"input_ready",input:shared,hashes});
  }
  let checkpoint=data.checkpoint||null;
  const valid_totals=(values,count)=>Array.isArray(values)&&values.length===count&&values.every(value=>Number.isSafeInteger(value)&&value>=0);
  const methods_in=part=>part?.summary?(part.summary.ordinary_methods||0)+(part.summary.generic_shared||0):-1;
  if(checkpoint&&(checkpoint.version!==checkpoint_version||!valid_totals(checkpoint.recovery_totals,checkpoint.count)||!checkpoint.dynamic&&Object.entries(checkpoint.parts||{}).some(([index,part])=>part&&methods_in(part)!==checkpoint.recovery_totals[index]))){
    checkpoint=null;self.postMessage({kind:'checkpoint_reset'});
  }
  let requested=data.mode==='dump'?1:checkpoint?.count||worker_count(data,navigator);
  for(;;){
    const peers=[],jobs=[],records=[];
    let count=1,method_shards=false,stage='recover',single_source=false;
    const phases=['fingerprint','signatures','program_analysis','build_assemblies','recover_methods','export_assemblies','zip_files'];
    let last_aggregate='',last_recovery='',recovery_totals=null,recovery_done=[],recover_started=false,recover_complete=false;
    const current_methods=[];
    let queue=null,planned_count=0;
    let recovery_timer=null,last_publish=-Infinity;
    function publish_recovery(){
      if(stage!=='recover'||!recover_started||recover_complete||!recovery_totals)return;
      const total=planned_count,done=recovery_done.reduce((sum,n)=>sum+n,0);
      const now=performance.now();
      if(done!==total&&now-last_publish<100)return;
      last_publish=now;
      let active=0,finished=0,oldest=null;
      for(let i=0;i<count;i++){
        if(queue?queue.closed[i]:recovery_done[i]===recovery_totals[i]){finished++;continue;}
        const item=current_methods[i];
        if(!item)continue;
        active++;
        if(!oldest||item.since<oldest.since)oldest=item;
      }
      const elapsed=oldest?Math.floor((now-oldest.since)/1000):0;
      const status=active+' processing · '+finished+' finished'+(count>active+finished?' · '+(count-active-finished)+' preparing':'');
      const detail=elapsed>=2?' · W'+(oldest.index+1)+' method #'+oldest.id+' · '+elapsed+'s':'';
      const combined={phase:'recover_methods',message:'recover methods · '+count+' workers · '+done+'/'+total+' · '+status+detail,done,total};
      const key=combined.message;
      if(key!==last_recovery){last_recovery=key;self.postMessage({kind:'progress',...combined});}
      recover_complete=done===total;
      if(!recover_complete&&recovery_timer===null&&typeof setInterval==='function')recovery_timer=setInterval(publish_recovery,250);
    }
    function init_recovery(values){
      if(!valid_totals(values,count))throw Error('Invalid shared recovery totals');
      planned_count=values.reduce((sum,n)=>sum+n,0);recovery_totals=values;recovery_done=Array(count).fill(0);
    }
    let reject_job;
    const failed_job=new Promise((_,reject)=>{reject_job=reject;});
    failed_job.catch(()=>{});
    function update(index,event){
      if(stage==='recover'&&count===1&&event.phase==='recover_methods'&&!recovery_totals)init_recovery([event.total]);
      if(stage==='recover'&&recovery_totals){
        if(event.phase==='recover_methods'){
          if(event.total!==(queue?queue.total:recovery_totals[index])||!Number.isSafeInteger(event.done)||event.done<recovery_done[index]||event.done>(queue?queue.groups[index].length:event.total))throw Error('Recovery method count differs from shared plan');
          if(Number.isSafeInteger(event.method_id))current_methods[index]={id:event.method_id,index,since:performance.now()};
          recovery_done[index]=event.done;recover_started=true;
          publish_recovery();
          return;
        }
      }
      if(event.phase&&Number.isInteger(event.done)&&Number.isInteger(event.total)){
        (records[index]??={})[event.phase]=event;
        if(stage==='recover'&&count>1){
          if(recover_started&&!recover_complete)return;
          const combined=aggregate_progress(records,count,recover_complete?['export_assemblies','zip_files']:phases.filter(phase=>phase!=='recover_methods'),event.phase);
          if(combined&&method_shards&&combined.phase==='export_assemblies'){combined.phase='export_assembly_shards';combined.message=combined.message.replace('export assemblies','export assembly shards');}
          if(combined){
            const key=JSON.stringify(combined);
            if(key!==last_aggregate){last_aggregate=key;self.postMessage({kind:'progress',...combined});}
          }
          return;
        }
        if(stage==='source'){
          if(event.phase.startsWith('source_types:')&&single_source)records[index].source_types=event;
          const source_phases=single_source?['source_types','source_assemblies','zip_source']:['source_assemblies','zip_source'];
          const completed=event.phase.startsWith('source_types:')?'source_types':event.phase;
          const combined=aggregate_progress(records,count,source_phases,completed);
          if(combined&&combined.phase==='source_assemblies'){combined.phase='source_shards';combined.message=combined.message.replace('source assemblies','source shards');}
          if(combined){const key=JSON.stringify(combined);if(key!==last_aggregate){last_aggregate=key;self.postMessage({kind:'progress',...combined});}}
          return;
        }
      }
      if(stage==='recover'&&count>1&&recover_started&&!recover_complete)return;
      if(index===0||count===1||stage==='merge')self.postMessage(event);
    }
    function create_peer(index){
      const peer=open_peer(event=>update(index,event),index?()=>{throw Error('Unexpected peer launch');}:launch,()=>{
        if(!queue)throw Error('No batch queue');
        recovery_done[index]=queue.groups[index].length;
        current_methods[index]=null;
        const batch=queue.take(index);
        recover_started=true;publish_recovery();
        return batch;
      });
      peers[index]=peer;
      return peer;
    }
    function save_part(index,part){
      if(part.kind==='part'){
        if(queue){
          const ids=part.summary.assigned_ids;
          if(!queue.closed[index]||!Array.isArray(ids)||ids.length!==queue.groups[index].length||ids.some((id,i)=>id!==queue.groups[index][i]))throw Error('Batch result mismatch');
          part.summary.stolen_methods=queue.stolen[index];
        }
        if(!recovery_totals||methods_in(part)!==(queue?queue.groups[index].length:recovery_totals[index]))throw Error('Recovered method count differs from shared plan');
        recovery_done[index]=methods_in(part);recover_started=true;publish_recovery();
        self.postMessage({kind:'checkpoint_part',index,part:{...part,progress_records:records[index]||{},bytes:new Blob([part.bytes])}});
      }
      return part;
    }
    function launch_worker(index,worker_count,shared_hashes,resources,snapshot=''){
      const peer=create_peer(index);
      const promise=peer.run({command:'recover',input:shared,hashes:shared_hashes,count:worker_count,index,resources,snapshot,
        assembly:data.assembly,typeFilter:data.typeFilter,unity:data.unity,mode:data.mode,knownKey:index?'':data.knownKey||''}).then(part=>save_part(index,part));
      promise.catch(reject_job);
      jobs[index]=promise;
      return promise;
    }
    function launch(message){
      count=message.count;method_shards=message.method_shards;
      records.length=count;
      init_recovery(message.recovery_totals);
      if(message.dynamic)queue=batch_queue(message.snapshot,recovery_totals);
      progress('Recovering · '+count+' workers');
      self.postMessage({kind:'checkpoint_meta',meta:{version:checkpoint_version,dynamic:!!queue,count,method_shards,snapshot:message.snapshot,hashes:message.hashes,key:message.key,recovery_totals:message.recovery_totals}});
      for(let index=1;index<count;index++)launch_worker(index,count,message.hashes,message.resources,message.snapshot);
    }
    try{
      if(checkpoint){
        count=checkpoint.count;method_shards=checkpoint.method_shards;
        records.length=count;
        init_recovery(checkpoint.recovery_totals);
        if(checkpoint.dynamic)queue=batch_queue(checkpoint.snapshot,recovery_totals,checkpoint.parts);
        progress('Restoring completed recovery shards');
        for(let index=0;index<count;index++){
          const saved=checkpoint.parts?.[index];
          if(saved?.key===checkpoint.key&&saved.bytes instanceof Blob){
            create_peer(index);
            const methods=methods_in(saved);
            recovery_done[index]=methods;
            records[index]={...saved.progress_records,recover_methods:{done:methods,total:methods}};
            jobs[index]=saved.bytes.arrayBuffer().then(buffer=>({...saved,bytes:new Uint8Array(buffer)}));
            jobs[index].catch(reject_job);
          }else launch_worker(index,count,checkpoint.hashes,new Map(),checkpoint.snapshot);
        }
      }else launch_worker(0,requested,hashes,new Map());
      const primary=await Promise.race([jobs[0],failed_job]);
      if(primary.kind==='cache_hit'){self.postMessage(primary);return;}
      if(primary.kind==='result'){self.postMessage(primary,[primary.bytes.buffer]);return;}
      const parts=await Promise.race([Promise.all(jobs),failed_job]);
      if(parts.length!==count||parts.some(part=>part.kind!=='part'||part.key!==primary.key))throw Error('Incomplete worker output');
      if(!recovery_totals||parts.reduce((sum,part)=>sum+methods_in(part),0)!==recovery_totals.reduce((sum,n)=>sum+n,0))throw Error('Incomplete method recovery plan');
      stage='merge';
      progress('Combining recovered assemblies');
      if(parts.some(part=>part.summary.method_set!==primary.summary.method_set||part.summary.planned_methods!==primary.summary.planned_methods))throw Error('Worker method set mismatch');
      let assembly_bytes;
      if(method_shards){
        const merge_parts=parts.map(part=>({bytes:part.bytes,summary:{emitted_tokens:part.summary.emitted_tokens}}));
        const merged=await peers[0].run({command:'merge',parts:merge_parts},merge_parts.map(part=>part.bytes.buffer));
        assembly_bytes=merged.bytes;
      }else assembly_bytes=join_archives(parts.map(part=>part.bytes));
      for(const part of parts)delete part.bytes;
      const assemblies={},weights={},type_counts={};
      for(const part of parts){
        Object.assign(assemblies,part.summary.source_assemblies);
        Object.assign(weights,part.summary.source_weights);
        Object.assign(type_counts,part.summary.source_counts);
      }
      const archive=new Blob([assembly_bytes]);
      for(const part of parts)delete part.summary.emitted_tokens;
      single_source=Object.keys(assemblies).length===1;
      let sources;
      stage='source';
      for(;;){
        const tasks=source_plan(assemblies,weights,count,type_counts);
        records.length=0;last_aggregate='';
        for(let i=0;i<tasks.length;i++){records[i]={source_assemblies:{done:0,total:tasks[i].length}};if(!tasks[i].length)Object.assign(records[i],{source_types:{done:0,total:0},zip_source:{done:0,total:0}});}
        progress('Decompiling C# · '+tasks.filter(group=>group.length).length+' workers');
        try{
          const source_parts=await Promise.all(tasks.map((group,index)=>group.length?peers[index].run({command:'source',assemblies:archive,tasks:group,mode:data.mode,typeFilter:data.typeFilter}):Promise.resolve(null)));
          sources=source_parts.filter(Boolean);
          break;
        }catch(error){
          if(count===1)throw error;
          peers.forEach(peer=>peer.close());
          peers.length=0;
          count=Math.max(1,Math.floor(count/2));
          progress('Retrying C# output · '+count+' workers');
          for(let index=0;index<count;index++)create_peer(index);
        }
      }
      stage='reports';progress('Packaging recovered ZIP');
      const json=combine_summary(parts,performance.now()-start,sources,method_shards);
      const reports=await peers[0].run({command:'reports',summary:json,report:parts.map(p=>p.report).join('')});
      const bytes=join_archives([assembly_bytes,...sources.map(source=>source.bytes),reports.bytes],true);
      self.postMessage({kind:'result',bytes,key:primary.key,label:primary.label},bytes instanceof Blob?[]:[bytes.buffer]);
      return;
    }catch(error){
      if(requested===1||(!checkpoint&&count===1&&stage==='recover'))throw error;
      requested=stage==='merge'?1:Math.max(1,Math.floor(requested/2));
      checkpoint=null;self.postMessage({kind:'checkpoint_reset'});
      progress('Retrying with '+requested+' workers · '+error.message);
    }finally{if(recovery_timer!==null)clearInterval(recovery_timer);peers.forEach(peer=>peer.close());}
  }
}

self.onmessage=async({data})=>{
  if(data.command==='batch'&&pending_batch){
    const resolve=pending_batch;
    pending_batch=null;
    resolve(JSON.stringify(data.ids));
    return;
  }
  if(busy)return;
  busy=true;
  try{if(data.command)await peer_command(data);else await recover(data);}
  catch(error){self.postMessage({kind:'error',message:String(error?.message||error)});}
  finally{busy=false;}
};
