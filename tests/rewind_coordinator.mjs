import fs from 'node:fs';
import assert from 'node:assert/strict';
import vm from 'node:vm';
import {worker_count,combine_summary,source_plan,aggregate_progress} from '../third_party/rewind/src/Rewind.Web/wwwroot/parallel.js';
const source=fs.readFileSync(new URL('../third_party/rewind/src/Rewind.Web/wwwroot/worker.js',import.meta.url),'utf8').replace(/^import .*;$/gm,'').replaceAll('import.meta.url',"'http://localhost/worker.js'");
const messages=[],workers=[];
let invalid_once=false,clock=0,pulse=null;
const input={binary:new Blob([new Uint8Array(64)]),metadata:new Blob([new Uint8Array(64)]),versionHead:new Uint8Array(0)};
const bytes=()=>new Uint8Array([1,2,3]);
const total_methods=96777;
const totals=count=>Array.from({length:count},(_,index)=>Math.floor(total_methods/count)+(index<total_methods%count?1:0));
function part(index,count){
  return {kind:'part',key:'key',label:'game',summary:{key:'key',ordinary_methods:totals(count)[index],assemblies_written:index?1:2,source_assemblies:{'Game.dll':'Game'},source_weights:{'Game.dll':20},emitted_tokens:{'Game.dll':[index+1]},timings:{}},report:'part'+index,bytes:bytes()};
}
class Worker{
  constructor(){workers.push(this);}
  terminate(){this.closed=true;}
  postMessage(data){
    this.commands??=[];this.commands.push(data.command);
    queueMicrotask(()=>{
      if(this.closed)return;
      if(data.command==='recover'){
        if(!data.index&&!data.snapshot)for(const phase of ['signatures 1/22 · fingerprints_0','role_census_1','role_census_2'])for(const done of [0,64,130])this.onmessage({data:{kind:'progress',phase,done,total:130,message:phase}});
        if(!data.index&&!data.snapshot&&data.count>1)this.onmessage({data:{kind:'launch',count:data.count,hashes:['a','b'],resources:new Map(),method_shards:true,snapshot:'snapshot',key:'key',recovery_totals:totals(data.count)}});
        const local=totals(data.count)[data.index];
        if(invalid_once&&data.index===0&&data.count>1){invalid_once=false;this.onmessage({data:{kind:'progress',phase:'recover_methods',done:0,total:local+1,message:'invalid'}});return;}
        this.onmessage({data:{kind:'progress',phase:'recover_methods',done:0,total:local,message:'recover'}});
        this.onmessage({data:{kind:'progress',phase:'recover_methods',method_id:731+data.index,done:1,total:local}});
        clock+=10000;
        pulse?.();
        this.onmessage({data:{kind:'progress',phase:'recover_methods',done:local,total:local,message:'recover'}});
        for(const done of [0,2])this.onmessage({data:{kind:'progress',phase:'export_assemblies',done,total:2,message:'export'}});
        this.onmessage({data:data.count===1?{...part(data.index,data.count),kind:'result'}:part(data.index,data.count)});
      }else if(data.command==='merge'){
        assert(data.parts.length>=2);
        this.onmessage({data:{kind:'merged',bytes:bytes()}});
      }else if(data.command==='source'){
        assert.equal(data.tasks.length,1);
        assert(data.tasks[0].count>=2);
        const task=data.tasks[0],local=Math.floor(100/task.count)+(task.index<100%task.count?1:0);
        this.onmessage({data:{kind:'progress',phase:'source_assemblies',done:0,total:1,message:'source'}});
        for(const done of [0,local])this.onmessage({data:{kind:'progress',phase:'source_types:Game',done,total:local,message:'source types'}});
        this.onmessage({data:{kind:'progress',phase:'source_assemblies',done:1,total:1,message:'source'}});
        this.onmessage({data:{kind:'source',summary:{source_types:local,source_expected:local,source_types_with_errors:0,source_ms:5},bytes:bytes()}});
      }else if(data.command==='reports'){
        const report=JSON.parse(data.summary);assert.equal(report.ordinary_methods,total_methods);assert.equal(report.source_types,100);assert.equal(report.assemblies_written,2);
        this.onmessage({data:{kind:'reports',bytes:bytes()}});
      }
    });
  }
}
globalThis.Worker=Worker;
function create(){
  const self={postMessage:data=>messages.push(data)};
  vm.runInContext(source,vm.createContext({self,Worker,worker_count,combine_summary,source_plan,aggregate_progress,join_archives:archives=>new Uint8Array(archives.length),navigator:{hardwareConcurrency:8,userAgent:'Desktop'},performance:{now:()=>clock},setInterval:fn=>{pulse=fn;return 1;},clearInterval:()=>{pulse=null;},Blob,Uint8Array,Map,Promise,Error,Number,Array,Object,JSON,Math}));
  return self;
}
const engine=create();
await engine.onmessage({data:{input,workers:2,assembly:'Game',mode:'full'}});
assert.equal(messages.at(-1).kind,'result');
assert(messages.some(m=>m.done===1&&m.message?.includes('W1 method #731 · 10s')));
assert(messages.some(m=>m.message?.includes('1 processing · 1 finished')));
assert.equal(pulse,null);
for(const phase of ['signatures 1/22 · fingerprints_0','role_census_1','role_census_2'])assert.deepEqual(messages.filter(m=>m.kind==='progress'&&m.phase===phase).map(m=>m.done),[0,64,130]);
assert.equal(messages.filter(m=>m.kind==='checkpoint_meta').length,1);
assert.equal(messages.filter(m=>m.kind==='checkpoint_part').length,2);
assert.equal(workers.length,2);
const saved=messages.find(m=>m.kind==='checkpoint_part'&&m.index===0).part;
const meta=messages.find(m=>m.kind==='checkpoint_meta').meta;
const progress_start=messages.length;
const before=workers.length;
await create().onmessage({data:{input,workers:2,assembly:'Game',mode:'full',checkpoint:{...meta,parts:[saved,null]}}});
assert.equal(messages.at(-1).kind,'result');
assert.equal(workers.length-before,2);
assert(!workers[before].commands.includes('recover'));
assert(workers[before+1].commands.includes('recover'));
function check_progress(events){
  const progress=events.filter(m=>m.kind==='progress'&&m.phase==='recover_methods');
  assert(progress.length);
  assert(progress.every(p=>p.total===total_methods),'global denominator changed');
  assert(progress.every((p,i)=>!i||p.done>=progress[i-1].done),'progress went backwards');
  assert.equal(progress.at(-1).done,total_methods);
}
check_progress(messages.slice(0,progress_start));
check_progress(messages.slice(progress_start));
assert.equal(meta.version,11);
const stale_start=messages.length;
const stale_workers=workers.length;
await create().onmessage({data:{input,workers:2,assembly:'Game',mode:'full',checkpoint:{...meta,version:10,parts:[saved,null]}}});
assert(messages.slice(stale_start).some(m=>m.kind==='checkpoint_reset'));
assert.equal(messages.at(-1).kind,'result');
assert(workers[stale_workers].commands.includes('recover'));
check_progress(messages.slice(stale_start));
for(const count of [1,4,8,16]){
  const start=messages.length;
  await create().onmessage({data:{input,workers:count,assembly:'Game',mode:'full'}});
  assert.equal(messages.at(-1).kind,'result');
  const trial=messages.slice(start);check_progress(trial);
  if(count>1){
    const exports=trial.filter(m=>m.phase==='export_assembly_shards'&&Number.isInteger(m.total));
    assert(exports.length&&exports.every(m=>m.total===2*count));
    assert.equal(exports.at(-1).done,2*count);
    const sources=trial.filter(m=>m.phase==='source_types'&&Number.isInteger(m.total));
    assert(sources.length&&sources.every(m=>m.total===100));
    assert.equal(sources.at(-1).done,100);
    assert(!trial.some(m=>m.phase==='source_types:Game'));
  }
}
invalid_once=true;
const retry_start=messages.length;
await create().onmessage({data:{input,workers:8,assembly:'Game',mode:'full'}});
assert.equal(messages.at(-1).kind,'result');
assert(messages.slice(retry_start).some(m=>m.kind==='checkpoint_reset'));
const retried=messages.slice(retry_start);
assert(retried.filter(m=>m.phase==="recover_methods").every(m=>m.total===total_methods));
check_progress(retried.slice(retried.findLastIndex(m=>m.kind==="checkpoint_reset")+1));
console.log('Rewind coordinator fixed 96777 methods at 1/2/4/8/16 workers, checkpoint resume passed');
const make_queue=vm.runInNewContext(source+'\nbatch_queue',{self:{}});
for(const size of [5138,96777]){
  for(const count of [2,8,11,16,32]){
    const plan=Array.from({length:count},()=>[]);
    for(let id=0;id<size;id++)plan[id%count].push(id);
    const snapshot=JSON.stringify({recovery_plan:plan});
    const lengths=plan.map(g=>g.length);
    const queue=make_queue(snapshot,lengths);
    const saved=Array(count).fill(null);
    const first=queue.take(count-1);
    while(queue.take(0).length){}
    assert(queue.stolen[0]>0);
    saved[0]={summary:{assigned_ids:queue.groups[0],ordinary_methods:queue.groups[0].length}};
    const resumed=make_queue(snapshot,lengths,saved);
    while(resumed.take(1).length){}
    assert.equal(resumed.groups[1].length,first.length);
    assert.deepEqual(Array.from(resumed.groups.flat()).sort((a,b)=>a-b),Array.from({length:size},(_,i)=>i));
    assert.throws(()=>resumed.take(0));
    saved[0].summary.assigned_ids[1]=saved[0].summary.assigned_ids[0];
    assert.throws(()=>make_queue(snapshot,lengths,saved));
  }
}
console.log('Dynamic batches, stolen work, checkpoint restore and duplicate rejection passed');
const original_post=Worker.prototype.postMessage;
const game_size=5138;
const groups=Array.from({length:11},()=>[]);
for(let id=0;id<game_size;id++)groups[id%11].push(id);
let final_summary;
Worker.prototype.postMessage=function(data){
  const emit=event=>this.onmessage({data:event});
  if(data.command==='recover'){
    this.index=data.index;
    this.ids=[];
    queueMicrotask(()=>{
      if(this.index===0&&!data.snapshot)emit({kind:'launch',count:11,hashes:['a','b'],resources:new Map(),method_shards:true,dynamic:true,snapshot:JSON.stringify({recovery_plan:groups}),key:'key',recovery_totals:groups.map(g=>g.length)});
      emit({kind:'progress',phase:'recover_methods',done:0,total:game_size});
      emit({kind:'request_batch'});
    });
  }else if(data.command==='batch'){
    const reply=()=>{
      if(data.ids.length){
        emit({kind:'progress',phase:'recover_methods',method_id:data.ids[0],done:this.ids.length,total:game_size});
        this.ids.push(...data.ids);
        clock+=130;
        emit({kind:'request_batch'});
      }else{
        const result=part(this.index,11);
        Object.assign(result.summary,{assigned_ids:this.ids,ordinary_methods:this.ids.length,stage_totals:{lift_calls:this.ids.length,translate_ms:1.5},planned_methods:game_size,method_set:'fixture',slow_methods:[{method_id:this.ids[0],elapsed_ms:100+this.index}]});
        emit(result);
      }
    };
    if(this.index===9)setImmediate(reply);else queueMicrotask(reply);
  }else if(data.command==='reports'){
    final_summary=JSON.parse(data.summary);
    queueMicrotask(()=>emit({kind:'reports',bytes:bytes()}));
  }else original_post.call(this,data);
};
const dynamic_start=messages.length;
await create().onmessage({data:{input,workers:11,assembly:'Game',mode:'fast'}});
assert.equal(messages.at(-1).kind,'result');
assert.equal(final_summary.ordinary_methods,game_size);
assert.equal(final_summary.worker_methods.length,11);
assert(final_summary.stolen_methods>0);
assert.equal(final_summary.stage_totals.lift_calls,game_size);
assert.equal(final_summary.stage_totals.translate_ms,16.5);
assert(!('assigned_ids' in final_summary));
assert.equal(final_summary.slow_methods[0].worker,11);
const dynamic_messages=messages.slice(dynamic_start);
const ticks=dynamic_messages.filter(m=>m.phase==='recover_methods');
assert(ticks.every((m,i)=>m.total===game_size&&(!i||m.done>=ticks[i-1].done)));
assert.equal(ticks.at(-1).done,game_size);
const restored_meta=dynamic_messages.find(m=>m.kind==='checkpoint_meta').meta;
const restored_parts=Array(11).fill(null);
for(const event of dynamic_messages.filter(m=>m.kind==='checkpoint_part'&&m.index%2===0))restored_parts[event.index]=event.part;
await create().onmessage({data:{input,workers:11,assembly:'Game',mode:'fast',checkpoint:{...restored_meta,parts:restored_parts}}});
assert.equal(messages.at(-1).kind,'result');
assert.equal(final_summary.worker_methods.reduce((n,x)=>n+x,0),game_size);
console.log('Dynamic coordinator with delayed worker and partial restart passed');
