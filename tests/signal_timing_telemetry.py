import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/signal_capture.cpp'
text = src.read_text()
data = text.split('        struct game_capture_timing {', 1)[1].split('        struct video_record {', 1)[0]
report = text.split('bool report_game_capture_timing(', 1)[1].split('bool start_buffer(', 1)[0]
emit = text.split('    game_capture_timing timing;\n', 1)[1].split('    output << ",\\"queued_input_frames\\":";', 1)[0]
code = r'''
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <limits>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>

static std::atomic<bool> g_capture_enabled{false};
''' + 'struct game_capture_timing {' + data + 'bool report_game_capture_timing(' + report + r'''
static std::string timing_status() {
    std::ostringstream output;
    game_capture_timing timing;
''' + emit + r'''
    return output.str();
}

int main() {
    const std::string unavailable = ",\"game_update_fps\":null,\"baseline_game_fps\":null,"
                                    "\"effective_capture_fps\":null,\"game_protection_state\":null";
    assert(timing_status() == unavailable);
    assert(!report_game_capture_timing(60, 60, 30, "protecting"));
    g_capture_enabled.store(true);
    assert(timing_status() == unavailable);
    assert(report_game_capture_timing(-1, -1, 0, "warming_up"));
    assert(timing_status() == ",\"game_update_fps\":null,\"baseline_game_fps\":null,"
                              "\"effective_capture_fps\":0,\"game_protection_state\":\"warming_up\"");
    assert(report_game_capture_timing(56.5, 59.5, 15, "protecting"));
    const std::string active = ",\"game_update_fps\":56.5,\"baseline_game_fps\":59.5,"
                               "\"effective_capture_fps\":15,\"game_protection_state\":\"protecting\"";
    assert(timing_status() == active);
    assert(!report_game_capture_timing(std::numeric_limits<double>::quiet_NaN(), 60, 15, "protecting"));
    assert(!report_game_capture_timing(50, -9, 15, "protecting"));
    assert(!report_game_capture_timing(50, 60, -1, "protecting"));
    assert(!report_game_capture_timing(50, 60, 15, "bad\"mode"));
    assert(!report_game_capture_timing(50, 60, 15, std::string(33, 'a')));
    assert(timing_status() == active);
    g_capture_enabled.store(false);
    assert(timing_status() == unavailable);
    clear_game_capture_timing();
    g_capture_enabled.store(true);
    assert(timing_status() == unavailable);
}
'''
with TemporaryDirectory() as work:
    cxx = Path(work) / 'timing.cpp'
    executable = Path(work) / 'timing'
    cxx.write_text(code)
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-pthread', cxx,
                    '-o', executable], check=True)
    subprocess.run([executable], check=True)
print('Signal timing telemetry: unavailable, active, validation and restart passed')
