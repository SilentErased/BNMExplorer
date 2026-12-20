-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--                   ./signal_imgui.lua
--             Signal / ImGui third-person camera

assert(is_main_thread(), "Run on the Unity main thread")
local config = {port=4194,bind="127.0.0.1",width=640,height=360,fps=30,bitrate=3000000,codec="h264"}
local camera_class = find_class("UnityEngine.Camera")
local player_class = find_class("GorillaLocomotion.Player")
assert(camera_class and camera_class:is_valid(), "Camera class missing")
assert(player_class and player_class:is_valid(), "Player class missing")
local camera = camera_class.main
if not camera or not is_valid(camera) then camera = scene.find_objects_of_type("UnityEngine.Camera")[1] end
assert(camera and is_valid(camera), "No active camera")
assert(type(signal.set_view_transform)=="function", "Signal view API missing")
assert(not web.url(), "Stop the previous script or reset the Lua workspace first")
local page = [=[
<style>
html,body{margin:0;height:100%;overflow:hidden}
body{background:#121417;color:#fff;font:13px/1.2 Consolas,"Courier New",monospace}
#signal-canvas{position:fixed;inset:0;width:100%;height:100%;object-fit:contain;z-index:0;pointer-events:none;background:transparent}
#signal-empty{z-index:1;pointer-events:none;font:13px/1.2 Consolas,"Courier New",monospace}
#orbit_surface{position:fixed;inset:0;z-index:2;touch-action:none}
.imgui-win,.imgui-win *{box-sizing:border-box;user-select:none}
.imgui-win{position:fixed;top:40px;left:40px;width:340px;max-width:calc(100vw - 8px);max-height:calc(100vh - 8px);background:rgba(15,15,15,.94);border:1px solid rgba(110,110,128,.5);z-index:3;display:flex;flex-direction:column;--accent:#4296fa;--tab-active:#3369ad;--frame:rgba(41,74,122,.54);--button:rgba(66,150,250,.4)}
.imgui-title{display:flex;align-items:center;gap:6px;padding:4px 6px;background:#294a7a;cursor:move;touch-action:none;flex:none}
.imgui-title.collapsed+.imgui-body{display:none}
.imgui-title.collapsed{background:rgba(10,10,10,.75)}
.imgui-body{padding:8px;display:flex;flex-direction:column;gap:5px;overflow:auto;min-height:0}
.tabs{display:flex;gap:2px;border-bottom:2px solid var(--accent);margin-bottom:4px}
.imgui-win .tab{padding:4px 8px;background:#1f3959;border:none;color:#fff;font:inherit;cursor:pointer;border-radius:0}
.imgui-win .tab:hover{background:var(--accent)}
.imgui-win .tab.active{background:var(--tab-active)}
.row{display:flex;align-items:center;gap:6px;min-width:0}
.imgui-win .btn{padding:4px 8px;background:var(--button);border:none;color:#fff;font:inherit;cursor:pointer;border-radius:0}
.imgui-win .btn:hover{background:var(--accent)}
.imgui-win .btn:active{background:#0f87fa}
.check{display:inline-flex;align-items:center;gap:6px;cursor:pointer;position:relative}
.check input{position:absolute;opacity:0;width:17px;height:17px;margin:0}
.check span{width:17px;height:17px;background:var(--frame);display:inline-grid;place-items:center;color:var(--accent);font-weight:bold}
.check:hover span{background:var(--button)}
.check input:checked+span::after{content:"✓"}
.check input:focus-visible+span{outline:1px solid white}
.slider-wrap{position:relative;flex:1;min-width:0;height:19px;background:var(--frame)}
.slider-wrap input[type=range]{width:100%;height:100%;margin:0;appearance:none;background:transparent;cursor:ew-resize}
.slider-wrap input[type=range]::-webkit-slider-thumb{appearance:none;width:12px;height:15px;background:#3d85e0}
.slider-wrap input[type=range]::-moz-range-thumb{width:12px;height:15px;background:#3d85e0;border:none;border-radius:0}
.slider-val{position:absolute;inset:0;display:grid;place-items:center;pointer-events:none}
.text-in{flex:1;min-width:0;padding:3px 5px;background:var(--frame);border:none;color:#fff;font:inherit;outline:none;user-select:text!important}
.text-in:focus{background:var(--button)}
.sep{border-top:1px solid rgba(110,110,128,.5);margin:3px 0}
.panel{display:none;flex-direction:column;gap:5px}
.panel.active{display:flex}
.field_label{width:88px;flex:none}
#status{overflow-wrap:anywhere;color:#b9c9de}
#reticle{position:fixed;left:50%;top:50%;width:14px;height:14px;transform:translate(-50%,-50%);border:1px solid white;border-radius:50%;pointer-events:none;z-index:2;box-shadow:0 0 2px black}
[hidden]{display:none!important}
</style>
<div id="orbit_surface" aria-label="Drag to orbit camera"></div>
<div id="reticle" hidden></div>
<div class="imgui-win" id="win">
  <div class="imgui-title" id="title"><span id="arrow">▾</span><span>Dear ImGui / Signal</span></div>
  <div class="imgui-body">
    <div class="tabs"><button class="tab active" data-tab="main">Main</button><button class="tab" data-tab="player">Player</button><button class="tab" data-tab="style">Style</button></div>
    <div class="panel active" id="tab-main">
      <label class="check"><input type="checkbox" id="third_person" checked><span></span>Third person</label>
      <div class="row"><div class="slider-wrap"><input type="range" id="orbit" min="-180" max="180" step="1" value="0"><div class="slider-val" id="orbit_label">0°</div></div><label class="field_label" for="orbit">Orbit</label></div>
      <div class="row"><div class="slider-wrap"><input type="range" id="pitch" min="-35" max="65" step="1" value="12"><div class="slider-val" id="pitch_label">12°</div></div><label class="field_label" for="pitch">Pitch</label></div>
      <div class="row"><div class="slider-wrap"><input type="range" id="distance" min="1" max="8" step="0.1" value="3.2"><div class="slider-val" id="distance_label">3.20</div></div><label class="field_label" for="distance">Distance</label></div>
      <div class="row"><div class="slider-wrap"><input type="range" id="height" min="-1" max="1" step="0.05" value="0"><div class="slider-val" id="height_label">0.00</div></div><label class="field_label" for="height">Height</label></div>
      <div class="sep"></div>
      <div class="row"><button class="btn" id="front">Front</button><button class="btn" id="back">Back</button><button class="btn" id="reset">Reset</button></div>
      <label class="check"><input type="checkbox" id="reticle_toggle"><span></span>Reticle</label>
      <div>Drag view to orbit. Wheel to zoom.</div>
    </div>
    <div class="panel" id="tab-player">
      <div class="row"><div class="slider-wrap"><input type="range" id="jump" min="0.1" max="3" step="0.05" value="1.1"><div class="slider-val" id="jump_label">1.10</div></div><label class="field_label" for="jump">Jump mult.</label></div>
      <div class="row"><button class="btn" id="apply">Apply</button><button class="btn" id="read">Read</button><button class="btn" id="restore">Restore</button></div>
      <div>Current: <span id="jump_current">—</span></div>
    </div>
    <div class="panel" id="tab-style"><div class="row"><input type="color" id="accent" value="#4296fa"><span>Accent color</span></div><label class="check"><input type="checkbox" id="transparent"><span></span>Transparent window</label></div>
    <div class="sep"></div><span id="status" role="status">Connecting...</span>
  </div>
</div>
<script>
(()=>{
  const by_id=id=>document.getElementById(id);
  const win=by_id('win'),title=by_id('title'),arrow=by_id('arrow'),surface=by_id('orbit_surface');
  let drag=null,orbit_drag=null,pending_view=null,busy=false,view_dirty=false;
  const queue=[];
  const clamp=(n,min,max)=>Math.max(min,Math.min(max,n));
  const place=(x,y)=>{win.style.left=clamp(x,0,Math.max(0,innerWidth-win.offsetWidth))+'px';win.style.top=clamp(y,0,Math.max(0,innerHeight-win.offsetHeight))+'px'};
  title.addEventListener('pointerdown',e=>{if(e.button!==0||drag)return;drag={id:e.pointerId,x:e.clientX,y:e.clientY,ox:win.offsetLeft,oy:win.offsetTop,moved:false};title.setPointerCapture(e.pointerId);e.preventDefault()});
  title.addEventListener('pointermove',e=>{if(!drag||drag.id!==e.pointerId)return;const dx=e.clientX-drag.x,dy=e.clientY-drag.y;if(Math.abs(dx)+Math.abs(dy)>3)drag.moved=true;if(drag.moved)place(drag.ox+dx,drag.oy+dy)});
  title.addEventListener('pointerup',e=>{if(!drag||drag.id!==e.pointerId)return;if(!drag.moved){const collapsed=title.classList.toggle('collapsed');arrow.textContent=collapsed?'▸':'▾'}drag=null;place(win.offsetLeft,win.offsetTop)});
  for(const name of ['pointercancel','lostpointercapture'])title.addEventListener(name,()=>{drag=null});
  addEventListener('resize',()=>place(win.offsetLeft,win.offsetTop));
  document.querySelectorAll('#win .tab').forEach(btn=>btn.addEventListener('click',()=>{document.querySelectorAll('#win .tab,#win .panel').forEach(el=>el.classList.remove('active'));btn.classList.add('active');by_id('tab-'+btn.dataset.tab).classList.add('active')}));
  const view_ids=['orbit','pitch','distance','height'];
  const defaults={orbit:0,pitch:12,distance:3.2,height:0};
  function update_label(id){const n=Number(by_id(id).value);by_id(id+'_label').textContent=(id==='orbit'||id==='pitch')?n.toFixed(0)+'°':n.toFixed(2)}
  function set_value(id,value){by_id(id).value=value;update_label(id)}
  async function flush(){if(busy)return;busy=true;try{while(queue.length||pending_view!==null){let value;if(queue.length)value=queue.shift();else{value=pending_view;pending_view=null}try{await web.send(value)}catch(e){by_id('status').textContent=String(e);view_dirty=false}}}finally{busy=false}}
  function send(value){if(queue.length>=32)return;queue.push(value);flush()}
  function send_view(){view_dirty=true;pending_view='view:'+view_ids.map(id=>by_id(id).value).join(':')+':'+(by_id('third_person').checked?'1':'0');flush()}
  for(const id of view_ids){update_label(id);by_id(id).addEventListener('input',()=>{update_label(id);send_view()})}
  by_id('third_person').onchange=send_view;
  by_id('front').onclick=()=>{set_value('orbit',0);by_id('third_person').checked=true;send_view()};
  by_id('back').onclick=()=>{set_value('orbit',180);by_id('third_person').checked=true;send_view()};
  by_id('reset').onclick=()=>{for(const id of view_ids)set_value(id,defaults[id]);by_id('third_person').checked=true;send_view()};
  by_id('reticle_toggle').onchange=e=>{by_id('reticle').hidden=!e.target.checked};
  by_id('jump').oninput=()=>update_label('jump');
  by_id('apply').onclick=()=>send('jump:'+by_id('jump').value);
  by_id('read').onclick=()=>send('read');by_id('restore').onclick=()=>send('restore');
  by_id('accent').oninput=e=>{win.style.setProperty('--accent',e.target.value);win.style.setProperty('--button',e.target.value+'66');win.style.setProperty('--tab-active',e.target.value+'b3')};
  by_id('transparent').onchange=e=>{win.style.background=e.target.checked?'rgba(15,15,15,.65)':'rgba(15,15,15,.94)'};
  surface.addEventListener('pointerdown',e=>{if(e.button!==0||orbit_drag||!by_id('third_person').checked)return;orbit_drag={id:e.pointerId,x:e.clientX,y:e.clientY,yaw:Number(by_id('orbit').value),pitch:Number(by_id('pitch').value)};surface.setPointerCapture(e.pointerId)});
  surface.addEventListener('pointermove',e=>{if(!orbit_drag||orbit_drag.id!==e.pointerId)return;const yaw=orbit_drag.yaw+(e.clientX-orbit_drag.x)*.35;set_value('orbit',((yaw+180)%360+360)%360-180);set_value('pitch',clamp(orbit_drag.pitch-(e.clientY-orbit_drag.y)*.25,-35,65));send_view()});
  for(const name of ['pointerup','pointercancel','lostpointercapture'])surface.addEventListener(name,()=>{orbit_drag=null});
  surface.addEventListener('wheel',e=>{if(!by_id('third_person').checked)return;e.preventDefault();set_value('distance',clamp(Number(by_id('distance').value)+Math.sign(e.deltaY)*.2,1,8));send_view()},{passive:false});
  web.onstate=text=>{let data;try{data=JSON.parse(text)}catch{by_id('status').textContent=text;return}by_id('status').textContent=data.status||'Ready';if(typeof data.jump==='number')by_id('jump_current').textContent=data.jump.toFixed(3);const matches=view_ids.every(id=>typeof data[id]==='number'&&Math.abs(Number(by_id(id).value)-data[id])<.001)&&data.third_person===by_id('third_person').checked;if(matches)view_dirty=false;if(!view_dirty&&!busy&&!orbit_drag){for(const id of view_ids)if(typeof data[id]==='number')set_value(id,data[id]);if(typeof data.third_person==='boolean')by_id('third_person').checked=data.third_person}};
  update_label('jump');place(win.offsetLeft,win.offsetTop);send('read');
})();
</script>
]=]
local state = {orbit=0,pitch=12,distance=3.2,height=0,third_person=true,status="Waiting for player"}
local saved_player,saved_value
local queued,task_id,stopped=false,nil,false
local base_yaw,previous_player,tracking_status
local last_x,last_y,last_z,last_yaw,last_pitch
local function valid(value)
    return value~=nil and value~=false and is_valid(value)
end
local function safe_property(obj,key)
    local ok,value=pcall(function() return obj[key] end)
    if ok then return value end
end
local function safe_field(obj,key)
    local ok,value=pcall(function() return obj:get_field(key) end)
    if ok then return value end
end
local function finite(value)
    return type(value)=="number" and value==value and math.abs(value)<math.huge
end
local function clamp(value,low,high)
    return math.max(low,math.min(high,value))
end
local function get_player()
    local player=safe_property(player_class,"Instance")
    if not valid(player) then player=safe_property(player_class,"_instance") end
    assert(valid(player), "Waiting for local player")
    return player
end
local function position_of(obj)
    if not valid(obj) then return end
    local transform=safe_property(obj,"transform")
    if not valid(transform) then return end
    local pos=safe_property(transform,"position")
    if pos and finite(pos.x) and finite(pos.y) and finite(pos.z) then return pos.x,pos.y,pos.z end
end
local function collider_center(player,key)
    local collider=safe_field(player,key)
    if not valid(collider) then return end
    local bounds=safe_property(collider,"bounds")
    local center=bounds and safe_property(bounds,"center")
    if center and finite(center.x) and finite(center.y) and finite(center.z) then return center.x,center.y,center.z end
    return position_of(collider)
end
local function anchor(player)
    local hx,hy,hz=collider_center(player,"headCollider")
    local bx,by,bz=collider_center(player,"bodyCollider")
    if hx and bx then return (hx+bx)*0.5,(hy+by)*0.5+state.height,(hz+bz)*0.5 end
    if hx then return hx,hy-0.25+state.height,hz end
    if bx then return bx,by+state.height,bz end
    local x,y,z=position_of(player)
    assert(x,"Player transform unavailable")
    return x,y+1.0+state.height,z
end
local function current_yaw()
    local transform=safe_property(camera,"transform")
    local euler=transform and safe_property(transform,"eulerAngles")
    return euler and finite(euler.y) and euler.y or 0
end
local function update_view(player)
    if not state.third_person then return end
    if previous_player~=player or base_yaw==nil then
        base_yaw=(current_yaw()+180)%360
        previous_player=player
    end
    local x,y,z=anchor(player)
    local yaw=(base_yaw+state.orbit)%360
    local pitch=state.pitch
    local yr,pr=math.rad(yaw),math.rad(pitch)
    local horizontal=state.distance*math.cos(pr)
    local cx=x-math.sin(yr)*horizontal
    local cy=y+state.distance*math.sin(pr)
    local cz=z-math.cos(yr)*horizontal
    if last_x and math.abs(cx-last_x)+math.abs(cy-last_y)+math.abs(cz-last_z)<0.0001 and yaw==last_yaw and pitch==last_pitch then return end
    assert(signal.set_view_transform(cx,cy,cz,yaw,pitch)~=false,"Signal view rejected")
    last_x,last_y,last_z,last_yaw,last_pitch=cx,cy,cz,yaw,pitch
end
local function read_jump(player)
    local value=player:get_field("jumpMultiplier")
    assert(finite(value),"Invalid jumpMultiplier")
    return value
end
local function publish(status)
    state.status=status or state.status
    local ok,value=pcall(function() return read_jump(get_player()) end)
    state.jump=ok and value or nil
    web.publish(json.encode(state))
end
local function restore()
    if saved_player and valid(saved_player) then saved_player:set_field("jumpMultiplier",saved_value) end
    saved_player,saved_value=nil,nil
end
local function shutdown()
    if stopped then return end
    stopped=true
    pcall(restore)
    pcall(signal.reset_view)
    pcall(signal.stop_camera)
    if task_id then pcall(cancel,task_id) end
    pcall(web.stop)
end
local function handle_event(event)
    if event=="read" then publish();return end
    if event=="restore" then restore();publish("Original jump restored");return end
    local a,b,c,d,mode=event:match("^view:([^:]+):([^:]+):([^:]+):([^:]+):([01])$")
    if a then
        a,b,c,d=tonumber(a),tonumber(b),tonumber(c),tonumber(d)
        assert(finite(a) and finite(b) and finite(c) and finite(d),"Invalid camera values")
        local was_third=state.third_person
        state.orbit=clamp(a,-180,180)
        state.pitch=clamp(b,-35,65)
        state.distance=clamp(c,1,8)
        state.height=clamp(d,-1,1)
        state.third_person=mode=="1"
        if state.third_person then
            if not was_third then base_yaw=nil;last_x=nil end
            update_view(get_player())
        else
            assert(signal.reset_view()~=false,"Unable to reset view")
            last_x=nil
        end
        publish(state.third_person and "Third person: tracking local player" or "Source camera")
        return
    end
    local text=event:match("^jump:([^:]+)$")
    if text then
        local value=tonumber(text)
        assert(finite(value) and value>=0.1 and value<=3,"Invalid jump multiplier")
        local player=get_player()
        if saved_player~=player then restore();saved_player,saved_value=player,read_jump(player) end
        player:set_field("jumpMultiplier",value)
        assert(math.abs(read_jump(player)-value)<0.0001,"Jump readback mismatch")
        publish("Jump multiplier applied")
    end
end
local function tick()
    queued=false
    if stopped then return end
    if not web.url() then shutdown();return end
    local ok,reason=pcall(function()
        local player=get_player()
        update_view(player)
    end)
    local next_status=ok and (state.third_person and "Third person: tracking local player" or "Source camera") or tostring(reason)
    if next_status~=tracking_status then tracking_status=next_status;publish(next_status) end
    for _=1,8 do
        local event=web.poll()
        if not event then break end
        local success,err=pcall(handle_event,event)
        if not success then publish(tostring(err)) end
    end
end
local ok,err=pcall(function()
    signal.set_codec(config.codec)
    signal.select_camera(camera)
    local url=web.start(config.port,page,config.bind,true)
    assert(url,"Unable to start Web server")
    assert(signal.start_camera(config.width,config.height,config.fps,config.bitrate)~=false,"Capture failed")
    print("Signal URL",url)
    print("Use adb forward tcp:4194 tcp:4194 for localhost video")
    publish("Starting third-person camera")
    task_id=every(0.05,function()
        if stopped or queued then return end
        if is_main_thread() then tick() else
            queued=true
            if not pcall(main_thread,tick) then queued=false end
        end
    end)
    tick()
end)
if not ok then shutdown();error(err) end
