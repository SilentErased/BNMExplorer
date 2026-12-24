const fs=require('node:fs');
const assert=require('node:assert/strict');
const vm=require('node:vm');
const source=fs.readFileSync('third_party/rewind/src/Rewind.Web/wwwroot/session.js','utf8').replace('import.meta.url',"'http://localhost/rewind/session.js'");
const records=new Map(),workers=[];
let hold_next_open=false,release_open=null;
const tick=()=>new Promise(resolve=>setImmediate(resolve));
const indexedDB={open(){
  const request={result:{
    close(){},
    transaction(){
      const tx={};let scheduled=false;
      const op=result=>{if(!scheduled){scheduled=true;queueMicrotask(()=>tx.oncomplete());}return{result};};
      tx.objectStore=()=>({
        get:key=>op(records.get(key)),
        put:(value,key)=>{records.set(key,value);return op(key);},
        delete:key=>{records.delete(key);return op(undefined);}
      });
      return tx;
    }
  }};
  if(hold_next_open){hold_next_open=false;release_open=()=>queueMicrotask(()=>request.onsuccess());}
  else queueMicrotask(()=>request.onsuccess());
  return request;
}};
class Worker{
  constructor(){workers.push(this);}
  postMessage(data){this.input=data;}
  terminate(){this.terminated=true;}
  send(data){this.onmessage({data});}
}
function broker(supported=true){
  const self={onconnect:null};
  vm.runInContext(source,vm.createContext({self,indexedDB,...(supported?{Worker}:{}),URL,Blob,Set,Error,Date}));
  return self;
}
async function connect(self){
  const messages=[],port={postMessage:data=>messages.push(data),start(){}};
  self.onconnect({ports:[port]});
  const send=data=>port.onmessage({data});
  send({kind:'attach'});await tick();
  return {messages,send,last:()=>messages.at(-1)};
}
(async()=>{
  const first_broker=broker(),first=await connect(first_broker);
  assert.equal(first.last().kind,'idle');
  const input={binary:new Blob(['binary']),metadata:new Blob(['metadata']),assembly:'Game',mode:'full'};
  const settings={assembly:'Game',mode:'full',label:'Binary'};
  first.send({kind:'start',input,settings});await tick();
  assert.equal(workers.length,1);assert.equal(records.get('active').input,input);
  workers[0].send({kind:'progress',phase:'recover_methods',done:7,total:9,message:'Recovering'});
  first.send({kind:'detach'});
  const second=await connect(first_broker);
  assert.equal(second.last().kind,'running');assert.equal(second.last().progress.done,7);assert.equal(workers.length,1);
  workers[0].send({kind:'result',key:'key',bytes:new Uint8Array([1,2,3])});await tick();
  assert.equal(second.last().kind,'completed');assert.equal(records.get('latest').key,'key');
  assert(!records.has('active'));assert(workers[0].terminated);
  second.send({kind:'ack',key:records.get('latest').key,created:records.get('latest').created});
  second.send({kind:'start',input,settings});await tick();
  assert.equal(workers.length,2);
  const shared={binary:new Blob(['prepared binary']),metadata:new Blob(['prepared metadata']),versionHead:new Uint8Array(0)};
  workers[1].send({kind:'input_ready',input:shared,hashes:['a','b']});
  await tick();
  hold_next_open=true;
  workers[1].send({kind:'checkpoint_meta',meta:{count:2,snapshot:'test',hashes:['a','b'],method_shards:true}});
  workers[1].send({kind:'checkpoint_part',index:0,part:{bytes:new Blob(['part']),summary:{key:'key'}}});
  await tick();
  assert(release_open);release_open();release_open=null;await tick();
  const preserved=records.get('active');
  const unsupported=await connect(broker(false));
  assert.equal(unsupported.last().kind,'unsupported');assert.equal(records.get('active'),preserved);assert.equal(workers.length,2);
  const restarted=await connect(broker());await tick();
  assert.equal(workers.length,3);assert.equal(restarted.last().kind,'running');
  assert.equal(workers[2].input.input,shared);
  assert.equal(workers[2].input.checkpoint.count,2);
  assert.equal(workers[2].input.checkpoint.parts[0].summary.key,'key');
  restarted.send({kind:'cancel'});await tick();
  assert.equal(restarted.last().kind,'cancelled');assert(workers[2].terminated);
  assert(!records.has('active'));assert.equal(records.get('latest').key,'key');
  restarted.send({kind:'start',input,settings});await tick();
  const late=workers.at(-1);
  hold_next_open=true;
  late.send({kind:'input_ready',input:shared,hashes:['a','b']});
  restarted.send({kind:'cancel'});
  await tick();
  assert(release_open);release_open();release_open=null;await tick();
  assert(!records.has('active'),'late input must not resurrect cancelled job');
  assert.equal(restarted.last().kind,'cancelled');
  process.stdout.write('Rewind broker reconnect, persistence, fallback restart and cancel passed\n');
})().catch(error=>{console.error(error);process.exitCode=1;});
