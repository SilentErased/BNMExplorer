const fs=require('node:fs');
const vm=require('node:vm');
const assert=require('node:assert/strict');
const path=require('node:path');
const src=fs.readFileSync(path.join(__dirname,'../BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp'),'utf8');
const script=src.split('<script>')[1].split('</script>')[0];
new vm.Script(script);
assert.doesNotMatch(src,/tab-profiler|pnl-profiler|mod_profile/);
const elements=new Map();
function element(){
  return {children:[],dataset:{},style:{},value:'',classList:{toggle(){},contains(){return false}},
    append(...items){this.children.push(...items)},add(item){this.append(item)},
    replaceChildren(){this.children=[]},addEventListener(key,handler){this[key]=handler},
    querySelectorAll(){return []},showModal(){this.open=true},offsetWidth:210,offsetHeight:320};
}
for(const match of src.matchAll(/id="(native_\w+)"/g)){
  assert(!elements.has(match[1]),match[1]);
  elements.set(match[1],element());
}
const document={addEventListener(){},getElementsByClassName(){return [element()]},getElementById(id){assert(elements.has(id),id);return elements.get(id)},createElement:element};
const context={document,innerWidth:390,innerHeight:650,URLSearchParams,setTimeout,clearTimeout,Option:class{},esc:String};
vm.createContext(context);
vm.runInContext(script.slice(script.indexOf('let native_history='),script.indexOf('function switch_tab(id)')),context);
const get=vm.runInContext('native_el',context);
const data={entry:'0x1000',size:8,rows:[{address:'0x1000',instruction:'bl 0x1004',offset:'0x10',target:'0x1004',bytes:'00'}]};
const response=value=>({ok:true,json:async()=>value});
async function run(){
  context.data=data;
  vm.runInContext('native_data=data',context);
  get('patch_at').value=data.entry;
  context.native_render();
  assert.match(get('rows').innerHTML,/native_selected/);
  assert.match(get('rows').innerHTML,/native_call/);
  context.native_menu_open({clientX:380,clientY:644});
  assert.equal(get('menu').style.left,'174px');
  assert.equal(get('menu').style.top,'324px');
  context.native_panel('debug');
  assert(!get('debug').hidden&&get('patch').hidden);
  context.fetch=async url=>{
    const offset=new URL(url,'http://localhost').searchParams.get('offset');
    if(offset==='0')return response({...data,next:'0x1004'});
    assert.equal(offset,'4');
    return response({...data,rows:[{literal:'<img>',offset:'0x14',address:'0x1004'}]});
  };
  await context.native_analyze('strings');
  assert.equal(get('result').children.at(-1).textContent,'0x14  "<img>"');
  context.fetch=async()=>response(data);
  const button={dataset:{address:data.entry},after(node){this.output=node}};
  await context.native_snippet(button);
  assert.match(button.output.textContent,/0x1000  RVA 0x10  bl/);
  let page=0;
  context.fetch=async()=>response({items:[{name:'T::M'+page,address:'0x1000'}],next:++page===1?80:0});
  await context.native_game();
  assert.match(get('result').children[0].textContent,/2 indexed methods · 1 types/);
  assert.equal(get('result').children.at(-1).children.at(-1).textContent,'0x1000  T::M1');
  const job=context.native_game();
  context.native_abort();
  await job;
  assert.equal(get('result').children.length,0);
  console.log('Native UI logic passed');
}
run().catch(error=>{console.error(error);process.exitCode=1});
