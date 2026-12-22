/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                      ./tree.js
          Measure collapsed scene rendering
*/

const fs=require('fs'),assert=require('assert');
const s=fs.readFileSync('BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp','utf8');
new Function(s.split('<script>')[1].split('</script>')[0]);
const tree={value:'',scrollTop:0,clientHeight:600},document={getElementById:()=>tree};
const esc=x=>x.replace(/&/g,'&amp;');
let scene_load_generation=0,selected_go_addr='',open_scene_nodes=new Set();
const all=Array.from({length:10000},(_,i)=>({addr:String(i+1),name:"GameObject "+i,parent:i<100?"0":String(1+i%100),active:true}));
const roots=all.slice(0,100).map(row=>({...row,expand:true}));
const api=new Function('document','esc','open_scene_nodes','selected_go_addr','render_scene_reference',
 s.slice(s.indexOf('const scene_pages='),s.indexOf("let insp_sig="))+';return {merge_branch,filter_scene,paint_scene,scene_pages}')(
 document,esc,open_scene_nodes,selected_go_addr,()=>{});
let times=[];
for(let i=0;i<11;++i){
 api.scene_pages.clear();
 const start=performance.now();
 api.merge_branch('0',roots,null);
 api.filter_scene();
 if(i)times.push(performance.now()-start);
}
times.sort((a,b)=>a-b);
console.log('10k collapsed median ms', (times[4]+times[5])/2, 'markup',tree.innerHTML.length,'root JSON',JSON.stringify({nodes:roots,next:null}).length);
assert((tree.innerHTML.match(/data-go=/g)||[]).length<50);
assert(!api.merge_branch('0',roots,null));
const next=roots.map(row=>({...row}));
next[0].name='changed';
assert(api.merge_branch('0',next,null));
api.filter_scene();
assert(tree.innerHTML.includes('changed'));
open_scene_nodes.add('1');
api.merge_branch('1',all.filter(row=>row.parent==='1'),null);
api.filter_scene();
assert(tree.innerHTML.includes('GameObject 100'));
tree.scrollTop=2300;
api.paint_scene();
assert(!tree.innerHTML.includes('changed'));
