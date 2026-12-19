const fs=require('fs'), assert=require('assert');
const h=fs.readFileSync('BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp','utf8');
const generate=new Function(h.slice(h.indexOf('function calls_quote'),h.indexOf('async function calls_copy'))+';return calls_script')();
const row={assembly:'Demo.dll',owner:'Demo.Component',f:'Write',schema:[
  {type:'System.String',editor:'string'}, {type:'System.Boolean',editor:'bool'},
  {type:'UnityEngine.Vector3',editor:'vector',components:3},
  {type:'Demo.Target',editor:'object',assembly:'Demo.dll'}]};
const values=[JSON.stringify('abc, "ok"'), 'false','(1, 2, 3)','Target@0xB'];
assert.throws(()=>generate(row,[null,...values.slice(1)],'0xA'));
assert.throws(()=>generate(row,values,'0xA)'));
console.log(`
local count=0
function is_main_thread() return true end
scene={invalidate_cache=function() end}
function vec3(x,y,z) return {x,y,z} end
function hex(x) return x end
function find_class(name,assembly)
  assert(assembly=='Demo.dll')
  local function valid() return true end
  local t={is_valid=valid}
  function t:find_objects() return {{addr=name=='Demo.Component' and '0xA' or '0xB',is_valid=valid}} end
  function t:get_method(f,s)
    assert(name=='Demo.Component' and f=='Write' and s=='System.String,System.Boolean,UnityEngine.Vector3,Demo.Target')
    local m={is_valid=valid,set_instance=function(self,obj) self.receiver=obj end}
    return setmetatable(m,{__call=function(self,label,flag,v,obj)
      assert(self.receiver.addr=='0xA' and label=='abc, "ok"' and flag==false and v[3]==3 and obj.addr=='0xB')
      count=count+1
      return 23
    end})
  end
  return t
end
`);
console.log(generate(row,values,'0xA'));
console.log('assert(count==1)');
console.log('local ok=pcall(function()');
console.log(generate(row,values,'0xC'));
console.log('end) assert(not ok and count==1)');
const preview=new Function(h.slice(h.indexOf('function calls_quote'),h.indexOf('async function calls_copy'))+';return calls_preview')();
const capture={...row,s:88,session:'12345',refs:[0,4],values,schema:row.schema.map(p=>({...p,assembly:''})),i:'0xA'};
const generated=generate(capture,values,'0xA');
assert(!generated.includes('find_objects'));
assert(generated.includes('recorded_object("12345", 88, 4)'));
const incomplete=preview({...capture,refs:[0]},values,'0xA');
assert(incomplete.warning&&incomplete.code.includes('error(')&&incomplete.code.includes('Demo.Target'));
console.log(`
local expired=false
function recorded_object(session,id,slot)
  assert(session=="12345" and id==88 and not expired)
  assert(slot==0 or slot==4)
  return {addr=slot==0 and '0xA' or '0xB'}
end
`);
console.log(generated);
console.log('assert(count==2) expired=true local ok=pcall(function()');
console.log(generated);
console.log('end) assert(not ok and count==2)');
const shade=generate({...capture,f:'SetColor',schema:[{type:'UnityEngine.Color',editor:'vector',components:4}],void:true},['(1, 1, 1, 1)'],'0xA');
assert(shade.includes('method(color(1, 1, 1, 1))')&&!shade.includes('Returned'));
const zero=generate({...capture,f:'Check',schema:[]},[],'0xA');
assert(zero.includes('method()')&&!zero.includes('find_objects'));
console.log(`
expired=false
function color(r,g,b,a) return {r=r,g=g,b=b,a=a} end
function find_class(name,assembly)
  return {get_method=function(_,n,s)
    return setmetatable({is_valid=function() return true end,set_instance=function(t,v) t.obj=v end},
      {__call=function(t,...)
        assert(t.obj.addr=='0xA')
        if n=='Check' then assert(select('#',...)==0) count=count+1 return false end
        local c=...
        assert(n=='SetColor' and s=='UnityEngine.Color' and c.r==1 and c.a==1)
        count=count+1
      end})
  end}
end
`);
console.log(shade,zero,'assert(count==4)');
const longText='Welcome\n\n'+('some text '.repeat(60))+' "end"';
const textRow={...capture,sceneNames:{0:'Display'},f:'UpdateText',void:true,schema:[{editor:'string',type:'System.String'},{editor:'bool',type:'System.Boolean'}]};
const screen=generate(textRow,[JSON.stringify(longText),'true'],'0xA');
assert(!/recorded_object|0xA|14451917162126/.test(screen));
assert(screen.includes('find_objects_of_type_all'));
const managed=generate({...capture,sceneNames:{}},values,'0xA');
assert(managed.includes('local function replay(arg4)')&&!managed.includes('recorded_object'));
console.log(`
local calls=0
local obj={name="Display", is_valid=function() return true end}
local list={obj}
function scene.find_objects_of_type_all(t) return list end
function find_class(name,assembly)
  return {get_method=function(_,n,s)
    assert(n=='UpdateText' and s=='System.String,System.Boolean')
    return setmetatable({is_valid=function() return true end,set_instance=function(t,v) assert(v==obj) end},
      {__call=function(_,str,flag)
        assert(str=='Welcome\\n\\n'..string.rep('some text ',60)..' "end"' and flag)
        calls=calls+1
      end})
  end}
end
local function run()
`);
console.log(screen);
console.log('end run() list={obj,obj} assert(not pcall(run)) list={} assert(not pcall(run)) assert(calls==1)');
