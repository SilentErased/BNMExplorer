const assert=require('node:assert/strict');
const fs=require('node:fs');
const source=fs.readFileSync('BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp','utf8');
const starts=source.indexOf('let calls_seq=0;'),ends=source.indexOf('async function calls_poll_status(');
assert(starts>=0&&ends>starts);
const nodes={};
const visibility={};
let active=true,requests=0,mode='idle',status={hooked:1,capacity:64,occupied:1,hits:0,recorded:0,muted:0,dropped:0,scene:{classes:1,queued:0}};
const document={
  hidden:false,
  getElementById(id){return nodes[id]??=(id==='pnl-calls'?{classList:{contains:()=>active}}:{textContent:'',removeAttribute(){},setAttribute(){}});},
  addEventListener(name,fn){visibility[name]=fn;}
};
let next_id=0;
const timers=new Map();
const setTimeout=(fn,ms)=>{const id=++next_id;timers.set(id,{fn,ms});return id;};
const clearTimeout=id=>timers.delete(id);
let sequence=0;
const fetch=async()=>{
  ++requests;
  if(mode==='error')throw Error('offline');
  const items=mode==='row'?[{s:++sequence,t:sequence,m:0,c:'Test',f:'Sample',a:''}]:[];
  return {ok:true,json:async()=>({session:'fixture',generation:0,items,seq:sequence,latest:sequence,retained:sequence})};
};
const harness=new Function('document','fetch','setTimeout','clearTimeout','get_status',source.slice(starts,ends)+`
  let calls_epoch=0;
  function calls_render(){calls_visible_count=calls_items.length;}
  async function calls_poll_status(){calls_last_status=get_status();calls_status_stale=false;}
  return {
    tick:calls_tick,show:calls_on_show,delay:calls_next_poll_delay,
    state:()=>({interval:calls_poll_interval,scheduled:calls_timer,rows:calls_items.length,polling:calls_polling}),
    activity:calls_poll_activity
  };
`)(document,fetch,setTimeout,clearTimeout,()=>status);
(async()=>{
  assert.equal(harness.delay(800,false,false),1600);
  assert.equal(harness.delay(2400,true,false),800);
  assert.equal(harness.delay(3200,false,false),3200);
  assert.equal(harness.delay(800,false,true),1600);
  assert.equal(harness.activity({paused:true,hits:2,muted:2},{paused:true,hits:3,muted:3},false),false);
  assert.equal(harness.activity({paused:true,hits:2},{paused:false,hits:2},false),true);
  await harness.tick();
  assert.equal(harness.state().interval,800);
  await harness.tick();
  assert.equal(harness.state().interval,1600);
  await harness.tick();await harness.tick();
  assert.equal(harness.state().interval,3200);
  assert.equal(timers.get(harness.state().scheduled).ms,3200);
  status={...status,scene:{classes:2,queued:4}};
  await harness.tick();
  assert.equal(harness.state().interval,800);
  status={...status,scene:{classes:2,queued:0}};
  mode='row';await harness.tick();
  assert.equal(harness.state().rows,1);
  assert.equal(harness.state().interval,800);
  status={...status,session:'fixture',generation:0,latest:310};
  await harness.tick();
  assert.equal(harness.state().interval,80);
  status={...status,latest:25};
  await harness.tick();
  assert.equal(harness.state().interval,400);
  mode='error';await harness.tick();
  assert.equal(harness.state().interval,1600);
  assert.match(nodes['calls-feed'].textContent,/unavailable/);
  status={...status,latest:sequence};mode='idle';document.hidden=true;visibility.visibilitychange();
  assert.equal(harness.state().scheduled,null);
  const old=requests;await harness.tick();assert.equal(requests,old);
  document.hidden=false;visibility.visibilitychange();
  for(let i=0;i<10;i++)await Promise.resolve();
  assert.equal(harness.state().interval,1600);
  active=false;await harness.tick();
  assert.equal(harness.state().scheduled,null);
  console.log('Calls adaptive read-only polling: idle backoff, scene workload/rows, failure, visibility and inactive tab passed');
})().catch(error=>{console.error(error);process.exitCode=1;});
