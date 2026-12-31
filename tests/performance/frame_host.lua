local callback,cancelled,message
local now=0
time={frameCount=0,unscaledDeltaTime=1/90}
function get_time() return now end
function main_thread(fn) fn() end
function on_update(fn) callback=fn return 1 end
function cancel(id) assert(id==1) cancelled=true end
local log=print
function print(value) message=value end
assert(loadfile("tests/performance/frame_sample.lua"))()
for i=0,3400 do
  time.frameCount=i
  now=i/90
  callback()
  if cancelled then break end
  callback()
end
assert(message and message:match("fps 90.00") and message:match("2700/2700"))
log(message)
