const assert=require('node:assert/strict');
const fs=require('node:fs');
const source=fs.readFileSync('BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp','utf8');
const nodes=new Map();
const document={getElementById(id){
  if(!nodes.has(id))nodes.set(id,{value:'',textContent:'',innerHTML:''});
  return nodes.get(id);
}};
const history=[];
const harness=new Function('document','history','fetch','esc',
  source.slice(source.indexOf('let calls_seq=0;'),source.indexOf('function calls_on_show()'))+
  source.slice(source.indexOf('function calls_visible()'),source.indexOf('function calls_render(){'))+
  source.slice(source.indexOf('function calls_download(){'),source.indexOf('function calls_quote'))+
  source.slice(source.indexOf('async function calls_poll_status('),source.indexOf('async function calls_watch(){'))+
  `
  let calls_scene_on=false;
  calls_save_json=(data,name)=>history.push({data,name});
  return {
    ingest:calls_ingest_log, reset:calls_reset_log, summary:()=>{calls_visible_count=calls_visible().length;calls_refresh_log_summary()},
    download:calls_download,diagnostics:calls_download_diagnostics,poll:calls_poll_status,
    state:()=>({seq:calls_seq,latest:calls_log_latest,retained:calls_log_retained,session:calls_log_session,generation:calls_log_generation,
      gaps:calls_log_gaps,evicted:calls_ui_evicted,rows:calls_items.length,origin:calls_time_origin,status_stale:calls_status_stale})
  }`
)(document,history,async()=>({ok:true,json:async()=>({hooked:5,capacity:64,occupied:7,ignored:1,hits:21,recorded:12,muted:4,dropped:5,callback_errors:0,
  busy:2,reentered:3,paused:true,limit:8,total_limit:10})}),String);
const batch=(items,seq,latest=seq,extra={})=>({session:'fixture',generation:0,cleared_through:100,retained:20,items,seq,latest,...extra});
const row=(s,t=1000+s,f='Measure')=>({s,t,m:2,c:'Demo.Sensor',f,a:'42',assembly:'Demo.dll'});
assert.equal(harness.ingest(batch([row(101),row(104)],104,110)),true);
assert.equal(harness.state().gaps,2);
assert.equal(harness.state().origin,1101);
harness.summary();
assert.match(document.getElementById('calls-log-coverage').textContent,/2 \/ 2 rows.*20 on device.*6 pending.*2 missing/);
assert.equal(harness.ingest(batch([],110)),false);
assert.equal(harness.state().gaps,8);
assert.equal(harness.state().seq,110);
assert.equal(harness.ingest(batch([],110)),false);
assert.equal(harness.state().gaps,8);
assert.throws(()=>harness.ingest(batch([row(111),row(111)],112)),/Invalid log sequence/);
assert.equal(harness.state().seq,110);
assert.equal(harness.state().gaps,8);
assert.equal(harness.ingest(batch([row(111,1111,'Other'),row(112)],112)),true);
document.getElementById('calls-filter').value='Other';
harness.summary();
assert.match(document.getElementById('calls-log-coverage').textContent,/1 \/ 4 rows.*3 hidden by filter/);
harness.download();
assert.equal(history[0].name,'calls');
assert.equal(history[0].data.length,1);
assert.equal(history[0].data[0].elapsedMs,10);
harness.diagnostics();
assert.equal(history[1].data.unavailable_record_positions,8);
assert.equal(history[1].data.filter_hidden_rows,3);
assert.equal(history[1].data.cursor,112);
assert.equal(history[1].data.latest,112);
assert.equal(history[1].name,'calls-diagnostics');
assert.equal(harness.ingest(batch(Array.from({length:4001},(_,i)=>row(113+i)),4113)),true);
assert.equal(harness.state().rows,4000);
assert.equal(harness.state().evicted,5);
assert.equal(harness.state().gaps,8);
assert.equal(harness.ingest(batch([row(4114)],4114,4114,{generation:1,cleared_through:4113})),true);
assert.equal(harness.state().rows,0);
assert.equal(harness.state().seq,4113);
assert.equal(harness.state().gaps,0);
assert.equal(harness.state().evicted,0);
assert.equal(harness.ingest(batch([row(4114)],4114,4114,{generation:1,cleared_through:4113})),true);
assert.equal(harness.state().rows,1);
assert.equal(harness.state().origin,5114);
assert.equal(harness.ingest(batch([row(4115)],4115,4115,{session:'restarted',generation:0,cleared_through:0})),true);
assert.equal(harness.state().seq,0);
assert.equal(harness.state().rows,0);
assert.equal(harness.state().session,'restarted');
assert.equal(harness.ingest(batch([row(10)],10,10,{session:'restarted',generation:0,cleared_through:0})),true);
assert.equal(harness.state().rows,1);
assert.equal(harness.state().gaps,9);
assert.equal(harness.ingest({items:[],seq:0,latest:0}),true);
assert.equal(harness.state().rows,0);
assert.equal(harness.state().seq,0);
(async()=>{
  await harness.poll();
  assert.match(document.getElementById('calls-status').innerHTML,/5 methods watched.*1 ignored.*capture paused.*21 hits.*12 recorded.*4 muted.*5 dropped.*2 busy.*3 reentrant/);
  assert.equal(document.getElementById('calls-limit').value,8);
  assert.equal(document.getElementById('calls-total-limit').value,10);
  assert.equal(harness.state().status_stale,false);
  console.log('Calls observation fixture passed: bounded retention, gaps, cursor, clear/restart, filter, stable export time, capture counters.');
})().catch(error=>{console.error(error);process.exitCode=1;});
