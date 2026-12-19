-- Run through tests/host.py against the isolated two-object fixture.
assert(PROBE_FIXTURE, "fixture only")
local r=probe.scan(100)
assert(#r==2 and #r:to_list()==2)
local n=0
for i,e in ipairs(r) do
  n=n+1
  assert(i==n and e:inspect()==e.object and e.address==e.object.addr+16)
end
assert(n==2)
probe.scan(100)[1]=300
r[2]=50
assert(#r:changed()==2 and r[1].previous==100 and r[2].value==50)
assert(#r:unchanged()==2)
assert(#r:next(50)==1)
local sig=probe.signature(r[1])
assert(sig:save("test"))
assert(probe.signature_load("test").text==sig.text)
assert(sig.text=="32 00 00 00" and #sig:find()==1)
assert(#probe.scan_signature("?? ?? 00 00")==2)
local f=probe.find("Fixture.health")
local o=r[1].object
assert(f:get(o)==50 and f:address(o)==o.addr+16)
f:set(o,22)
assert(probe.find("Fixture.Increment"):call(o,3)==25 and f:get(o)==25)
assert(#r:changed()==1 and r[1].previous==50)
local job=probe.begin(nil,"any")
assert(not job:step())
job:cancel()
assert(job.cancelled and job:step())
local small=probe.scan(nil,"any",1)
assert(small.truncated and #small==1)
assert(not pcall(probe.scan_signature,"?0"))
assert(not pcall(probe.find,"Fixture.missing"))
assert(not pcall(function() r[99]=3 end))
