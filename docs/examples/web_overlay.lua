assert(is_main_thread(), "Run on the Unity main thread")
local camera = find_class("UnityEngine.Camera").main
if not camera or not is_valid(camera) then camera = scene.find_objects_of_type("UnityEngine.Camera")[1] end
assert(camera and is_valid(camera), "No active camera")
local page = [[
<style>
#tools{position:fixed;left:16px;bottom:16px;display:flex;align-items:center;gap:8px;flex-wrap:wrap;background:#101114dc;padding:12px;border-radius:12px}
#dot{position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);border:2px solid #ff924d;border-radius:50%;width:10px;height:10px;pointer-events:none}
</style>
<div id="dot"></div>
<div id="tools">
<button onclick="web.send('left')">Left</button>
<button onclick="web.send('right')">Right</button>
<button onclick="web.send('reset')">Follow camera</button>
<button onclick="document.getElementById('dot').toggleAttribute('hidden')">Reticle</button>
<output id="status">Connecting</output>
</div>
<script>web.onstate=text=>document.getElementById('status').textContent=text</script>
]]
signal.set_codec("h265")
signal.select_camera(camera)
local url = web.start(4194,page,"127.0.0.1",true)
local ok, err = pcall(signal.start_camera,640,360,30,3000000)
if not ok then web.stop() error(err) end
print(url)
web.publish("Following camera")
local yaw
local function handle()
    for i=1,8 do
        local event = web.poll()
        if not event then break end
        if event=="reset" then
            yaw = nil
            signal.reset_view()
            web.publish("Following camera")
        elseif event=="left" or event=="right" then
            yaw = ((yaw or camera.transform.eulerAngles.y)+(event=="left" and -15 or 15))%360
            signal.set_view_rotation(yaw,0)
            web.publish(string.format("Yaw %.1f",yaw))
        end
    end
end
local queued = false
local function run()
    queued = false
    handle()
end
every(0.05,function()
    if queued or not web.url() then return end
    if is_main_thread() then handle() else
        queued = true
        if not pcall(main_thread,run) then queued=false end
    end
end)
