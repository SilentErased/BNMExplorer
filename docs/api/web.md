# Web server

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/web)

Start with a local page. Use the URL returned by web.start, including its token. Add the video canvas only when the page needs it.

## Host a page on your network

~~~text
web.start([port, html, bind, signal_video]) -> url
web.asset(path, bytes, mime)
web.url() -> url or nil
web.poll() -> string or nil
web.publish(text)
web.stop()
~~~

### Start a page

Serve a full HTML document or a fragment without a camera. The default is port 4194, bind address `0.0.0.0`, video disabled. Open the full printed URL from another device on the same permitted network. If the reported IP belongs to another interface, replace just the host with the phone's Wi-Fi IPv4 address. The bind address is not the browser address.

### Limit access

The server uses unencrypted HTTP. Anyone with the random URL can access the page and its controls. Use only a trusted network. Bind to `127.0.0.1` for local use. True and false also select all interfaces and loopback respectively. One server per Lua runtime. Stop, Reset, workspace restart or process exit closes it.

### Serve files

Use relative paths like `style.css`. Only explicitly published assets are served, never the workspace directory. For example, use `web.asset("icon.png", assert(fs.read("icon.png")), "image/png")` after start. Files stay in memory until replaced or stopped. Browser scripts, styles and images may use the same origin. External resources are restricted.

### Send events

The injected browser helper `web.send(value)` posts a string or JSON. Lua receives strings with `web.poll()`. Only process known actions. `web.onstate` receives the latest published text when it changes. Events are FIFO, up to 128 messages of 16 KiB each. State is limited to 256 KiB. The downloadable counter example works without Unity camera access.

### Open the page

The full token URL accepts requests with or without the trailing slash. The short form redirects to the canonical URL.

[Download examples/web_lan.lua](https://silenterased.github.io/BNMExplorer/examples/web_lan.lua)

### Example

~~~lua
local url = web.start(4194, [[
<h1>Hello from LuaBNM</h1>
<button onclick="web.send('ping')">Ping</button>
<output id="reply"></output>
<script>web.onstate=t=>document.getElementById('reply').textContent=t</script>
]], "0.0.0.0")
print(url) -- Open the full URL, including its token
every(0.1,function()
    if web.poll()=="ping" then web.publish("Pong "..get_time()) end
end)
~~~

## Optional Signal video

~~~text
web.start(4194, html_fragment, "127.0.0.1", true)
~~~

Pass true as the fourth argument to add a Signal canvas behind your controls. Start capture in the same workspace script. Use `adb forward tcp:4194 tcp:4194` and the full printed URL on a PC with WebCodecs and HEVC. LAN HTTP may lack WebCodecs. Switching tabs keeps the overlay feed active. Exit stops capture. web.stop() closes only the page server.

A plain LAN HTTP origin may not expose WebCodecs. If the page says video needs a secure context, bind to loopback and use ADB forwarding. The controls work on LAN independently of the decoder. The draggable Signal debug example is available in `examples/signal_imgui.lua`.

[Download examples/signal_imgui.lua](https://silenterased.github.io/BNMExplorer/examples/signal_imgui.lua)

### Example

~~~lua
local camera = find_class("UnityEngine.Camera").main
assert(camera and is_valid(camera))
signal.select_camera(camera)
signal.start_camera(640,360,24)
print(web.start(4194,"<h2>Live</h2>","127.0.0.1",true)) -- Local page URL with a Signal canvas
~~~

