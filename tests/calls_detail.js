const assert=require('node:assert/strict');
const fs=require('node:fs');
const source=fs.readFileSync('BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp','utf8');
const section=(a,b)=>source.slice(source.indexOf(a),source.indexOf(b,source.indexOf(a)));
const nodes=new Map();
const document={getElementById(id){
  if(!nodes.has(id))nodes.set(id,{value:'',checked:false,textContent:''});
  return nodes.get(id);
}};
const history=[];
const status={session:'run',generation:3,oldest:2000};
let fail=false;
const fake_fetch=async url=>{
  if(fail&&url.includes('reasons'))throw Error('offline');
  const body=url.includes('methods')?{...status,total:1,methods:[
    {id:7,c:'Probe',f:'Rare',n:10,d:9,recorded:1,method_limit:5,global_limit:4,last_seq:1,last_thread:77,ignored_hits:0}
  ]}:url.includes('reasons')?{matches:1,evicted:0,rows:[{code:'N3',method:'Probe::Short',detail:'Unsupported entry'}]}:status;
  return {ok:true,json:async()=>body};
};
const harness=new Function('document','history','fetch',
  section('let calls_seq=0;','function calls_on_show()')+
  section('function calls_visible()','function calls_render(){')+
  section('function calls_download(){','function calls_quote')+
  section('function calls_method_summary','function calls_reason_search')+
  'calls_save_json=(data,name)=>history.push({data,name}); return {ingest:calls_ingest_log,visible:calls_visible,save:calls_export_details,describe:calls_method_summary};'
)(document,history,fake_fetch);
const button={disabled:false,textContent:'Diagnostics'};
(async()=>{
  const items=Array.from({length:5001},(_,i)=>({s:i+1,t:123+i,c:'Probe',f:i?'Busy':'Rare',m:i?3:7}));
  harness.ingest({...status,items,seq:5001,latest:5001,retained:5000});
  assert.equal(harness.visible().length,4000);
  document.getElementById('calls-latest').checked=true;
  assert.deepEqual(harness.visible().map(row=>row.f),['Rare','Busy']);
  document.getElementById('calls-filter').value='rare';
  assert.equal(harness.visible().length,1);
  await harness.save(button);
  const report=history[0].data;
  assert(report.detail_consistent&&report.detail_complete&&report.browser_same_generation);
  assert.equal(report.older_method_samples,1);
  assert.equal(report.methods[0].method,'Probe::Rare');
  assert.equal(report.methods[0].global_limit,4);
  assert.equal(report.refusals[0].code,'N3');
  assert(!button.disabled);
  assert.match(harness.describe({n:1,last_seq:5,recorded:1,method_limit:2},100),/evicted on device.*2 method limit/);
  fail=true;
  await harness.save(button);
  assert.equal(history[1].data.detail_complete,false);
  harness.ingest({...status,items:[],seq:5001,latest:5001,generation:4,cleared_through:5001});
  assert.equal(harness.visible().length,0);
  console.log('Rare row retention, search, complete and partial diagnostics, reset passed');
})().catch(error=>{console.error(error);process.exitCode=1});
