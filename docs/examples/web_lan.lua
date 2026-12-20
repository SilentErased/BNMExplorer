local page = [[
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>LuaBNM Remote</title>
<link rel="stylesheet" href="style.css">
</head>
<body>
<main>
<small>LUABNM / LAN</small>
<h1>Counter</h1>
<output id="value">0</output>
<div>
<button onclick="web.send('minus')">−</button>
<button onclick="web.send('reset')">Reset</button>
<button onclick="web.send('plus')">+</button>
</div>
</main>
<script>
web.onstate = text => document.getElementById('value').textContent = text
</script>
</body>
</html>
]]
local css = [[
body{margin:0;display:grid;place-items:center;min-height:100vh;background:#101115;color:#efeff2;font:16px system-ui}
main{width:min(85vw,340px);padding:24px;background:#1a1b20;border:1px solid #36383f;border-radius:20px}
small{color:#ffa365;letter-spacing:2px}
h1{font-size:20px;margin:12px 0}
output{display:block;text-align:center;padding:24px;font:64px monospace}
div{display:flex;gap:10px}
button{flex:1;padding:14px;background:#303239;border:0;color:white;border-radius:10px;font-size:18px;cursor:pointer}
button:last-child{background:#ff9353;color:#121212}
]]
local url = web.start(4194,page,"0.0.0.0")
web.asset("style.css",css,"text/css")
print(url)
local count = 0
web.publish("0")
local task
task = every(0.1,function()
    if not web.url() then cancel(task) return end
    for i=1,16 do
        local event = web.poll()
        if not event then break end
        if event=="plus" then count=count+1
        elseif event=="minus" then count=count-1
        elseif event=="reset" then count=0 end
        web.publish(tostring(count))
    end
end)
