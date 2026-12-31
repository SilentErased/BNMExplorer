# Performance checks

Run these commands from the BNMExplorer source root on Linux. For the host Lua check, put the LuXO directory next to the repository as a sibling or adjust the path at the top of the test. The test only loads the supplied local menu code. Use trusted local files.

```bash
cpp=BNMExplorerDEBUG/app/src/main/cpp
checks=tests/performance
python3 -B "$checks/xr_host.py"
python3 -B "$checks/scheduler_host.py"
g++ -std=c++20 -O2 -I"$cpp/Include/autodetect" "$checks/resolver_host.cpp" -o /tmp/resolver_host
/tmp/resolver_host
g++ -std=c++20 -w -O3 -I"$cpp/lua" "$checks/bench_main.cpp" "$cpp"/lua/*.c -o /tmp/luabnm_host
printf 'menu_path="../LuXO/"\n' > /tmp/luabnm_menu.lua
cat "$checks/menu_host.lua" >> /tmp/luabnm_menu.lua
/tmp/luabnm_host /tmp/luabnm_menu.lua ../LuXO/*.lua ../LuXO/mods/*.lua
```

The timing column reports median microseconds per callback in seven runs of 5,000 callbacks after 300 warmups. The four counts are scalar or batched XR calls, vector reads, class lookups and color constructions in the last run. This host fixture uses mock Unity objects and controllers. To use the compatibility path, set `batch=false` before loading the test. For a VM comparison, build the same host with `-Os` and use the original menu.

Run frame_sample.lua inside LuaBNM after the main thread hook is active. It waits five seconds, then measures 30 seconds. The FPS average uses Unity frame numbers. The frame-time percentiles cover sampled frames only. Repeated callbacks in a single frame are ignored. Compare matched scenes, refresh rates, temperatures and camera settings. Report coverage along with the percentiles.

For the nametag and sampling checks, use the same host binary from the source root. The nametag fixture exercises the combined transform call, a missing method and a failed invocation. The sampler uses a synthetic clock with repeated callbacks.

```bash
/tmp/luabnm_host tests/performance/nametags_host.lua
/tmp/luabnm_host tests/performance/frame_host.lua
```
