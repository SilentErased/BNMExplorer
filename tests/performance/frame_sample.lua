main_thread(function()
  local samples={}
  local started,first,previous
  local warmup=get_time()+5
  local task
  task=on_update(function()
    local now=get_time()
    if now<warmup then return end
    local frame=time.frameCount
    if previous==frame then return end
    previous=frame
    if not first then
      started,first=now,frame
      return
    end
    local delta=time.unscaledDeltaTime
    if delta>0 then samples[#samples+1]=delta*1000 end
    local elapsed=now-started
    if elapsed<30 then return end
    cancel(task)
    assert(#samples>0 and frame>first,"Unity frame counters unavailable")
    table.sort(samples)
    local function quantile(p) return samples[math.ceil(#samples*p)] end
    print(string.format("fps %.2f | p50 %.2f ms | p95 %.2f ms | p99 %.2f ms | sampled %d/%d",
      (frame-first)/elapsed,quantile(.5),quantile(.95),quantile(.99),#samples,frame-first))
  end)
end)
