const fs=require('node:fs'),assert=require('node:assert/strict')
const page=fs.readFileSync('BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp','utf8')
const source=page.slice(page.indexOf('const highlight_defaults='),page.indexOf('function ue_copy_results'))
const code=[]
const api=async(path,data)=>{
  assert.equal(path,'lua/exec')
  code.push(data.code)
  return {output:'BNM_BOUNDS\t1'}
}
const stored={width_multiplier:2,start_width:0.03,end_width:0.02,start_color:'#ff0000',end_color:'#0000ff',start_alpha:1,end_alpha:0.5}
const ui=new Function('ue_api','calls_quote','cur_ns','cur_cls','cur_asm','setTimeout','localStorage','ue_target','ue','ue_log','alert',source+';return {highlight_one,highlight_class,clear_highlight,ue_bounds}')(api,JSON.stringify,'Demo','Target','Assembly-CSharp.dll',fn=>fn(),{getItem:()=>JSON.stringify(stored)},{ns:'Demo',name:'Target',a:'Assembly-CSharp.dll'},()=>({value:'RocketShip'}),()=>{},message=>{throw Error(message)})
async function test(){
  const button={textContent:'Highlight'}
  await ui.highlight_one(button,'0xA123')
  await ui.highlight_one(button,'A123')
  await ui.highlight_class(button)
  await ui.clear_highlight(button)
  await ui.ue_bounds()
  await ui.ue_bounds(true)
  assert.equal(code.length,6)
  for(const i of [0,1,2,4])assert(code[i].startsWith('highlight.settings({width_multiplier=2,start_width=0.03,end_width=0.02,start_color={1,0,0,1},end_color={0,0,1,0.5}})'))
  assert(code[4].includes('highlight.box("Demo.Target","RocketShip",16,"Assembly-CSharp.dll")'))
  assert.equal(code[5],'highlight.stop()')
  assert(!code[3].includes('highlight.settings'))
  assert.equal(code[0],code[1])
  assert(code[0].includes('highlight.object(wrap("0xA123"))'))
  assert(code[2].includes('highlight.box("Demo.Target","",64,"Assembly-CSharp.dll")'))
  assert(code[3].includes('highlight.stop()'))
  assert(page.includes('highlight_class(this)'))
  assert(page.includes("highlight_one(this,'${d.addr}')"))
  assert(page.includes("highlight_one(this,'${entry.addr}')"))
  console.log('PASS hierarchy, class, instance, Object Explorer, clear and persisted styles')
}
test().catch(error=>{console.error(error);process.exitCode=1})
