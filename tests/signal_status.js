const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = fs.readFileSync(path.join(__dirname, '../BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp'), 'utf8');
const start = source.indexOf('function signal_show_capture_stats');
const stop = source.indexOf('async function signal_status_refresh', start);
assert(start >= 0 && stop > start);
const field = {hidden: true, textContent: ''};
const ctx = {document: {getElementById: () => field}};
vm.runInNewContext('let signal_capture_sample=null;\n' + source.slice(start, stop), ctx);
const stream = {
  source_mode: 'rgba_byte_buffer', codec: 'h264', width: 704, height: 396,
  fps_target: 60, enabled: true, encoder_ready: true, captured_frames: 500, dropped_input_frames: 0
};
ctx.signal_show_capture_stats(stream, 1000);
assert(!field.hidden && /Pixel buffer.+60 requested fps/.test(field.textContent) && !/capture fps/.test(field.textContent));
ctx.signal_show_capture_stats({...stream, captured_frames: 530, dropped_input_frames: 4}, 2000);
assert(/30\.0 capture fps · 4 input drops/.test(field.textContent));
ctx.signal_show_capture_stats({...stream, captured_frames: 535, game_update_fps: 27.1,
  baseline_game_fps: 58.9, effective_capture_fps: 15, game_protection_state: 'game_slow'}, 2250);
assert(/15 capture limit · 27\.1 Unity update fps \(baseline 58\.9\) · Protecting game FPS/.test(field.textContent));
ctx.signal_show_capture_stats({...stream, captured_frames: 536, game_update_fps: null,
  baseline_game_fps: null, game_protection_state: 'sampling'}, 2500);
assert(/Sampling before camera render/.test(field.textContent) && !/Unity update fps/.test(field.textContent));
ctx.signal_show_capture_stats({...stream, captured_frames: 10}, 3000);
assert(!/capture fps/.test(field.textContent));
ctx.signal_show_capture_stats(null, 4000);
assert(field.hidden);
ctx.signal_show_capture_stats({...stream, captured_frames: 600}, 5000);
assert(!field.hidden && !/capture fps/.test(field.textContent));
console.log('Signal HUD separates target, capture rate and dropped inputs.');
