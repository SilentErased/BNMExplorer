/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                 ./signal_capture.hpp
           Capture and encode Unity frames
*/

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <memory>

namespace signal_capture {

struct encoded_packet {
    uint64_t id = 0;
    int64_t pts_us = 0;
    uint32_t flags = 0;
    bool keyframe = false;
    bool discontinuity = false;
    std::string codec;
    int width = 0;
    int height = 0;
    std::shared_ptr<const std::vector<uint8_t>> data;
};

void install_hook();
bool start(int width, int height, int fps, int bitrate, std::string& error);
bool start_texture(uint32_t texture, int source_width, int source_height, int width, int height, int fps, int bitrate, std::string& error, bool fresh_frames = false);
bool publish_render_texture_frame();
bool report_game_capture_timing(double game_fps, double baseline_fps, double capture_fps, std::string_view state);
bool start_buffer(int width, int height, int fps, int bitrate, std::string& error);
bool submit_rgba(const uint8_t* data, size_t size, int width, int height, bool flip_vertical = false);
void report_error(const std::string& error);
bool encoder_ready();
int encoder_state();
std::string codec_name();
bool buffer_input_mode();
std::string last_error();
uint64_t submitted_input_frames();
uint64_t dropped_input_frames();
uint64_t captured_frames();
bool hook_installed();
void stop();
bool enabled();
void set_hevc(bool enabled);
bool wait_next(uint64_t after, encoded_packet& packet, int timeout_ms);
std::string status_json();

}
