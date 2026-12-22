local function read(path)
    local f = assert(io.open(path, 'rb'))
    local s = f:read('*a')
    f:close()
    return s
end

local capture, template = ...
capture = capture or read('docs/examples/freecamera_h265.lua')
template = template or read('tools/signal_follow.lua.in')
local wrapper = (template:gsub('@capture', function() return capture end))

local function test(backend, target, refresh, pending_frame, scenario)
    local now, render_count, submit_count, published = 0, 0, 0, 0
    local render_cost = scenario and (scenario.cost or .002) or .004
    local legacy = scenario and scenario.legacy
    local has_frame_publish = not (scenario and scenario.old_native)
    local reported = {}
    local running, ready, queued, interval, cancelled, pending = false, false, nil, nil, false, false
    local source = {
        enabled = true, name = 'Main Camera',
        transform = {position = {x = 0, y = 0, z = 0}, rotation = {}},
        gameObject = {activeInHierarchy = true},
        GetInstanceID = function() return 7 end
    }
    local clone = {enabled = false, transform = {}, pixelRect = {m_Width = 704, m_Height = 396}}
    function clone:get_method()
        return setmetatable({is_valid = function() return true end}, {
            __call = function()
                render_count = render_count + 1
                now = now + render_cost
            end
        })
    end
    local time = {frameCount = 0}
    if scenario and scenario.no_frame_count then time.frameCount = nil end
    local go = {SetActive = function() end, add_component = function() return clone end, destroy = function() end}
    local texture = {Create = function() return true end, Release = function() end, destroy = function() end}
    local readback = {
        destroy = function() end,
        ReadPixels = function(_, _, _, _, mips) assert(mips == false) end,
        GetPixels32 = function() return 'raw' end
    }
    local classes = {
        ['UnityEngine.Camera'] = {main = source}, ['UnityEngine.Time'] = time,
        ['UnityEngine.RenderTexture'] = {new = function() return texture end},
        ['UnityEngine.GameObject'] = {new = function() return go end},
        ['UnityEngine.Rect'] = {}, ['UnityEngine.Texture2D'] = {new = function() return readback end}
    }
    function find_class(name) return assert(classes[name], name) end
    function is_valid(obj) return obj ~= nil end
    function is_main_thread() return true end
    function get_time() return now end
    function has_tick_hook() return true end
    function every(seconds, callback) interval = seconds; queued = callback; return 1 end
    function cancel(id) assert(id == 1); cancelled = true end
    function vec3(x, y, z) return {x = x, y = y, z = z} end
    dev = {main_tasks = function() end}
    signal = {
        _source = function() return source end,
        stop_camera = function() running = false; return true end,
        select_camera = function() return source end,
        start_render_texture_encoder = function(t, w, h, f, _, fresh)
            assert(t == texture and w == 704 and h == 396 and f == target and fresh == (not legacy and has_frame_publish))
            running = true
            return backend
        end,
        publish_render_texture_frame = has_frame_publish and function() published = published + 1; return true end or nil,
        report_game_capture_timing = function(fps, baseline, effective, mode)
            reported = {fps = fps, baseline = baseline, effective = effective, mode = mode}
            return true
        end,
        camera_status = function() return {running = running} end,
        encoder_ready = function() return ready end,
        encoder_running = function() return running end,
        readback_pending = function() return pending end,
        request_render_texture_readback = function() submit_count = submit_count + 1 end,
        push_rgba = function() submit_count = submit_count + 1; return true end
    }
    assert((loadstring or load)(wrapper))()
    local settings = not scenario and {protect_game = false} or scenario and scenario.settings
    if scenario and not legacy and not settings then settings = {protect_game = true} end
    assert(signal.start_camera(704, 396, target, 7300000, settings))
    assert(math.abs(interval - (legacy and 1 / target or 0)) < 0.000001)
    assert(not signal.camera_status().observed_unity_fps)
    queued()
    assert(render_count == 0)
    ready = true
    if legacy then
        local expected_renders = 0
        for n = 1, target do
            now = n * interval
            time.frameCount = n
            pending = n == pending_frame
            queued()
            if not pending then expected_renders = expected_renders + 1 end
            assert(render_count == expected_renders)
        end
        local result = signal.camera_status()
        assert(result.running and result.game_protection_state == "legacy_interval")
        assert(result.effective_capture_fps == target and result.rendered_frames == expected_renders)
        assert(result.skipped_pending == (pending_frame and 1 or 0))
        assert(not result.protect_game and result.render_ms_mean == nil and result.submit_ms_mean == nil)
        assert(not reported.effective and published == 0)
        assert(submit_count == (backend == "texture" and 0 or expected_renders))
        assert(signal.stop_camera() and cancelled and not signal.camera_status().running)
        queued()
        assert(render_count == expected_renders)
        return
    end
    if scenario then
        local wall, next_frame = 0, 0
        local function simulate(duration, frame_rate, is_pending)
            local target_time = wall + duration
            local prior_frames = next_frame
            local prior_wall = wall
            while wall < target_time do
                now = wall
                next_frame = next_frame + 1
                if not scenario.no_frame_count then time.frameCount = next_frame end
                pending = is_pending == true and next_frame % 7 ~= 0
                local previous_render_count = render_count
                queued()
                local visible_intervals = scenario.closed_loop and render_count > previous_render_count and 2 or 1
                wall = wall + visible_intervals / frame_rate
            end
            return (next_frame - prior_frames) / (wall - prior_wall)
        end
        if scenario.closed_loop then
            simulate(4, refresh)
            local game_rate = simulate(6, refresh)
            local limit = signal.camera_status().effective_capture_fps
            assert(signal.stop_camera() and cancelled)
            return game_rate, limit
        end
        simulate(.5, refresh)
        assert(render_count == 0, "capture must not run during the initial baseline")
        simulate(.5, refresh)
        local initial = signal.camera_status()
        assert(initial.protect_game and initial.effective_capture_fps == math.min(30, target))
        if scenario.no_frame_count then
            assert(initial.baseline_game_fps == nil and initial.game_protection_state == "cpu_budget_only")
        else
            assert(math.abs(initial.baseline_game_fps - refresh) < 1)
        end
        if settings and settings.lightweight_camera then
            assert(clone.allowHDR == false and clone.allowMSAA == false and clone.depthTextureMode == 0)
            assert(source.allowHDR == nil and source.allowMSAA == nil and source.depthTextureMode == nil)
        end
        local before = {
            renders = render_count,
            effective = initial.effective_capture_fps
        }
        local function read_status()
            local value = signal.camera_status()
            value.last_interval_renders = render_count - before.renders
            return value
        end
        scenario.verify(simulate, read_status)
        assert(published == (backend == "texture" and has_frame_publish and render_count or 0))
        local status = signal.camera_status()
        assert(reported.effective == status.effective_capture_fps and reported.mode == status.game_protection_state)
        assert(reported.baseline == status.baseline_game_fps)
        assert(signal.stop_camera() and cancelled)
        local stopped_render_count = render_count
        queued()
        assert(render_count == stopped_render_count)
        return
    end
    for i = 0, refresh - 1 do
        now = i / refresh + (i % 2 == 1 and -.0006 or 0)
        time.frameCount = i + 1
        pending = i == pending_frame
        queued()
        local rendered = render_count
        queued()
        assert(rendered == render_count)
    end
    local expected = math.min(target, refresh) - (pending_frame and 1 or 0)
    assert(render_count == expected and submit_count == (backend == 'texture' and 0 or expected))
    assert(published == (backend == 'texture' and expected or 0))
    now = 1
    local status = signal.camera_status()
    assert(status.running and status.width == 704 and status.height == 396 and status.fps == target)
    assert(status.rendered_frames == expected and status.unity_frame_count == refresh)
    assert(status.observed_unity_fps == refresh)
    assert(math.abs(status.render_ms_mean - 4) < .001 and math.abs(status.render_ms_max - 4) < .001)
    assert(status.skipped_pending == (pending_frame and 1 or 0))
    now = 6
    time.frameCount = refresh + 300
    pending = false
    queued()
    queued()
    assert(render_count == expected + 1)
    assert(signal.stop_camera() and cancelled and not signal.camera_status().running)
    queued()
    assert(render_count == expected + 1)
end

test('texture', 60, 60)
test('buffer', 30, 60)
test('buffer', 60, 30)
test('async_buffer', 60, 60, 8)
test('texture', 60, 60, nil, {
    settings = {protect_game = true, lightweight_camera = true},
    verify = function(simulate, status)
        simulate(7, 60)
        local result = status()
        assert(result.effective_capture_fps == 60 and result.protection_changes >= 2, "healthy player should ramp to 60")
        assert(result.game_update_fps >= 58 and result.rest_count == 0)
    end
})
test('texture', 60, 60, nil, {
    verify = function(simulate, status)
        simulate(6.5, 25)
        local under_load = status()
        assert(under_load.effective_capture_fps == 5 and under_load.rest_count > 0, "heavy player must downshift and yield")
        assert(under_load.game_update_fps < 26 and under_load.last_interval_renders < 100)
        simulate(26, 60)
        assert(status().effective_capture_fps >= 30, "recovery must ramp up again, not stay at floor")
    end
})
test('buffer', 60, 60, nil, {
    cost = .012,
    verify = function(simulate, status)
        simulate(6, 60)
        local result = status()
        assert(result.effective_capture_fps <= 20 and result.protection_changes > 1, "CPU submission budget must work even at 60 game updates")
        assert(result.capture_ceiling_fps == 30, "sync fallback must not probe past 30")
    end
})
test('async_buffer', 60, 60, nil, {
    verify = function(simulate, status)
        simulate(6, 60, true)
        local result = status()
        assert(result.effective_capture_fps <= 20 and result.skipped_pending > 0, "readback backpressure must downshift")
    end
})
test('texture', 60, 60, nil, {
    no_frame_count = true,
    old_native = true,
    verify = function(simulate, status)
        simulate(8, 60)
        local result = status()
        assert(result.effective_capture_fps == 30 and result.game_update_fps == nil, "missing Unity telemetry must not trigger unsafe recovery")
    end
})
local fixed_game, fixed_capture = test('texture', 60, 60, nil, {
    closed_loop = true, cost = .009, settings = {protect_game = false}
})
local guarded_game, guarded_capture = test('texture', 60, 60, nil, {
    closed_loop = true, cost = .009, settings = {protect_game = true}
})
assert(fixed_capture == 60 and guarded_capture < fixed_capture)
assert(guarded_game > fixed_game + 10)
print(string.format('Synthetic two-vblank cost model: game %.1f -> %.1f, capture limit %d -> %d', fixed_game, guarded_game, fixed_capture, guarded_capture))
test('texture', 60, 60, nil, {legacy = true})
test('buffer', 30, 60, nil, {legacy = true})
test('async_buffer', 60, 60, 8, {legacy = true})
test('texture', 30, 60, nil, {legacy = true, settings = {lightweight_camera = true}})
print('Signal mocked circuit: 4 v6.0 default and 11 explicit pacing scenarios passed')
