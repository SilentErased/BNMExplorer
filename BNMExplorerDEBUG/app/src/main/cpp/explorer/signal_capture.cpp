/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                 ./signal_capture.cpp
           Capture and encode Unity frames
*/

#include "signal_capture.hpp"
#include "signal_cadence.hpp"
#include "signal_texture_gate.hpp"

#include <android/log.h>
#include <android/native_window.h>
#include <dobby.h>
#include <dlfcn.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cctype>
#include <cstring>
#include <deque>
#include <iterator>
#include <memory>
#include <mutex>
#include <sstream>
#include <sys/types.h>
#include <thread>
#include <utility>

#ifndef EGL_RECORDABLE_ANDROID
#define EGL_RECORDABLE_ANDROID 0x3142
#endif

#ifndef EGL_OPENGL_ES3_BIT_KHR
#define EGL_OPENGL_ES3_BIT_KHR 0x0040
#endif

#ifndef EGL_CONTEXT_MAJOR_VERSION_KHR
#define EGL_CONTEXT_MAJOR_VERSION_KHR 0x3098
#endif

#ifndef EGL_CONTEXT_MINOR_VERSION_KHR
#define EGL_CONTEXT_MINOR_VERSION_KHR 0x30FB
#endif

#ifndef EGL_SYNC_FLUSH_COMMANDS_BIT_KHR
#define EGL_SYNC_FLUSH_COMMANDS_BIT_KHR 0x0001
#endif

#ifndef GL_TIMEOUT_IGNORED
#define GL_TIMEOUT_IGNORED 0xFFFFFFFFFFFFFFFFull
#endif

#define SIGNAL_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "BNMExplorer", __VA_ARGS__)
#define SIGNAL_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "BNMExplorer", __VA_ARGS__)
#define SIGNAL_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "BNMExplorer", __VA_ARGS__)

namespace signal_capture {
    namespace {

        using egl_swap_buffers_fn = EGLBoolean (*)(EGLDisplay, EGLSurface);
        using egl_presentation_time_fn = EGLBoolean (*)(EGLDisplay, EGLSurface, EGLnsecsANDROID);

        struct capture_config {
            int width = 1280;
            int height = 720;
            int fps = 60;
            int bitrate = 8000000;
            bool buffer_input = false;
        };

        struct raw_frame {
            std::vector<uint8_t> rgba;
            int64_t pts_us = 0;
        };

        struct gl_state {
            GLint read_framebuffer = 0;
            GLint draw_framebuffer = 0;
            GLint viewport[4] = {0, 0, 0, 0};
            GLint program = 0;
            GLint vao = 0;
            GLint array_buffer = 0;
            GLint active_texture = GL_TEXTURE0;
            GLint texture_2d = 0;
            GLint blend = 0;
            GLint depth = 0;
            GLint cull = 0;
            GLint scissor = 0;
            GLint stencil = 0;
            GLint rasterizer_discard = 0;
            GLboolean color_mask[4] = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
            GLfloat clear_color[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        };

        struct game_capture_timing {
            double game_fps = -1;
            double baseline_fps = -1;
            double capture_fps = -1;
            std::string state;
        };

        static std::mutex g_game_timing_mutex;
        static game_capture_timing g_game_timing;

        static void clear_game_capture_timing() {
            std::lock_guard<std::mutex> lock(g_game_timing_mutex);
            g_game_timing = {};
        }

        struct video_record {
            encoded_packet packet;
        };

        static std::atomic<bool> g_capture_enabled{false};
        static std::atomic<int> g_media_state{0};
        static std::atomic<bool> g_hook_installed{false};
        static std::atomic<uint64_t> g_frame_counter{0};
        static std::mutex g_config_mutex;
        static capture_config g_config;
        static std::mutex g_status_mutex;
        static std::string g_error;
        static std::mutex g_codec_mutex;
        static AMediaCodec* g_codec = nullptr;
        static ANativeWindow* g_encoder_window = nullptr;
        static std::thread g_codec_thread;
        static std::atomic<bool> g_codec_thread_running{false};
        static std::atomic<bool> g_input_thread_running{false};
        static std::atomic<bool> g_buffer_input_mode{false};
        static std::atomic<int> g_input_color_format{21};
        static std::atomic<ssize_t> g_reserved_input_buffer_index{-1};
        static int g_input_stride = 0;
        static int g_input_slice_height = 0;
        static std::mutex g_input_mutex;
        static std::condition_variable g_input_cv;
        static std::deque<raw_frame> g_input_queue;
        static std::vector<uint8_t> g_spare_rgba;
        static std::atomic<uint64_t> g_dropped_input_frames{0};
        static std::atomic<uint64_t> g_submitted_input_frames{0};
        static std::mutex g_video_mutex;
        static std::condition_variable g_video_cv;
        static std::deque<video_record> g_video_queue;
        static size_t g_video_queue_bytes = 0;
        static uint64_t g_video_sequence = 0;
        static std::vector<uint8_t> g_codec_config;
        static std::string g_codec_name = "avc1.42e01f";
        static std::atomic<bool> g_prefer_hevc{false};
        static std::atomic<bool> g_active_hevc{false};
        static const char* active_mime() { return g_active_hevc.load() ? "video/hevc" : "video/avc"; }
        static int g_active_width = 1280;
        static int g_active_height = 720;
        static int g_active_fps = 60;
        static int g_active_bitrate = 8000000;
        static std::mutex g_session_mutex;
        static std::mutex g_render_mutex;
        static signal_timing::texture_frame_gate g_texture_frame_gate;
        static std::atomic<uint64_t> g_texture_frames_published{0};
        static std::atomic<uint64_t> g_texture_frames_coalesced{0};
        static std::atomic<uint64_t> g_texture_frames_submitted{0};
        static std::atomic<uint64_t> g_texture_idle_swaps{0};
        static EGLDisplay g_egl_display = EGL_NO_DISPLAY;
        static EGLContext g_game_context = EGL_NO_CONTEXT;
        static EGLSurface g_game_draw_surface = EGL_NO_SURFACE;
        static EGLSurface g_game_read_surface = EGL_NO_SURFACE;
        static EGLContext g_encoder_context = EGL_NO_CONTEXT;
        static EGLSurface g_encoder_surface = EGL_NO_SURFACE;
        static bool g_separate_encoder_context = false;
        static GLuint g_capture_texture = 0;
        static std::atomic<GLuint> g_external_texture{0};
        static std::atomic<int> g_external_width{0};
        static std::atomic<int> g_external_height{0};
        static std::atomic<bool> g_external_source{false};
        static GLuint g_capture_fbo = 0;
        static int g_capture_source_width = 0;
        static int g_capture_source_height = 0;
        static GLuint g_encoder_program = 0;
        static GLuint g_encoder_vao = 0;
        static GLuint g_encoder_vbo = 0;
        static GLint g_encoder_sampler = -1;
        static egl_presentation_time_fn g_presentation_time = nullptr;
        static egl_swap_buffers_fn g_original_swap_buffers = nullptr;
        static thread_local bool g_inside_capture = false;
        static signal_timing::frame_cadence g_capture_cadence;
        static signal_timing::minimum_frame_interval g_legacy_capture_interval;
        static std::chrono::steady_clock::time_point g_last_gl_init_attempt{};

        static void set_error(const std::string& value) {
            std::lock_guard<std::mutex> lock(g_status_mutex);
            g_error = value;
        }

        static std::string get_error() {
            std::lock_guard<std::mutex> lock(g_status_mutex);
            return g_error;
        }

        static bool has_start_code(const uint8_t* data, size_t size, size_t offset = 0) {
            if (!data || offset + 3 > size) return false;
            if (data[offset] == 0 && data[offset + 1] == 0 && data[offset + 2] == 1) return true;
            return offset + 4 <= size && data[offset] == 0 && data[offset + 1] == 0 && data[offset + 2] == 0 && data[offset + 3] == 1;
        }

        static std::vector<uint8_t> to_annex_b(const uint8_t* data, size_t size) {
            std::vector<uint8_t> output;
            if (!data || size == 0) return output;
            if (has_start_code(data, size)) {
                output.assign(data, data + size);
                return output;
            }
            size_t cursor = 0;
            bool parsed = false;
            while (cursor + 4 <= size) {
                uint32_t length = (static_cast<uint32_t>(data[cursor]) << 24) |
                                  (static_cast<uint32_t>(data[cursor + 1]) << 16) |
                                  (static_cast<uint32_t>(data[cursor + 2]) << 8) |
                                  static_cast<uint32_t>(data[cursor + 3]);
                cursor += 4;
                if (length == 0 || length > size - cursor) break;
                output.insert(output.end(), {0, 0, 0, 1});
                output.insert(output.end(), data + cursor, data + cursor + length);
                cursor += length;
                parsed = true;
            }
            if (!parsed || cursor != size) {
                output.clear();
                output.insert(output.end(), {0, 0, 0, 1});
                output.insert(output.end(), data, data + size);
            }
            return output;
        }

        static std::string codec_from_sps(const std::vector<uint8_t>& data) {
            if (g_active_hevc.load()) return "hev1.1.6.L153.B0";
            for (size_t i = 0; i + 7 < data.size(); ++i) {
                size_t header = 0;
                if (i + 4 < data.size() && data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 0 && data[i + 3] == 1) header = i + 4;
                else if (i + 3 < data.size() && data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1) header = i + 3;
                else continue;
                if (header + 3 < data.size() && (data[header] & 0x1F) == 7) {
                    char value[16] = {};
                    std::snprintf(value, sizeof(value), "avc1.%02X%02X%02X", data[header + 1], data[header + 2], data[header + 3]);
                    std::string result(value);
                    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    return result;
                }
            }
            return "avc1.42E01F";
        }

        static void append_codec_config(AMediaFormat* format, const char* key, std::vector<uint8_t>& target) {
            if (!format) return;
            void* data = nullptr;
            size_t size = 0;
            if (!AMediaFormat_getBuffer(format, key, &data, &size) || !data || size == 0) return;
            auto converted = to_annex_b(static_cast<const uint8_t*>(data), size);
            target.insert(target.end(), converted.begin(), converted.end());
        }

        static constexpr uint32_t signal_key_frame_flag = 1u;

        static void publish_packet(const uint8_t* data, size_t size, const AMediaCodecBufferInfo& info) {
            if (!data || size == 0) return;
            std::vector<uint8_t> normalized = to_annex_b(data, size);
            if (normalized.empty()) return;
            bool keyframe = (info.flags & signal_key_frame_flag) != 0;
            encoded_packet packet;
            packet.pts_us = info.presentationTimeUs;
            packet.flags = static_cast<uint32_t>(info.flags);
            packet.keyframe = keyframe;
            packet.codec = g_codec_name;
            packet.width = g_active_width;
            packet.height = g_active_height;
            auto payload = std::make_shared<std::vector<uint8_t>>();
            if (keyframe && !g_codec_config.empty()) {
                payload->reserve(g_codec_config.size() + normalized.size());
                payload->insert(payload->end(), g_codec_config.begin(), g_codec_config.end());
                payload->insert(payload->end(), normalized.begin(), normalized.end());
            } else {
                *payload = std::move(normalized);
            }
            packet.data = std::move(payload);
            std::lock_guard<std::mutex> lock(g_video_mutex);
            packet.id = ++g_video_sequence;
            g_video_queue_bytes += packet.data->size();
            g_video_queue.push_back({std::move(packet)});
            while (g_video_queue.size() > 180 || g_video_queue_bytes > 16 * 1024 * 1024) {
                g_video_queue_bytes -= g_video_queue.front().packet.data->size();
                g_video_queue.pop_front();
            }
            g_video_cv.notify_all();
        }

        static void codec_drain_loop(AMediaCodec* codec) {
            std::vector<uint8_t> config;
            while (g_codec_thread_running.load(std::memory_order_acquire)) {
                AMediaCodecBufferInfo info{};
                ssize_t index = AMediaCodec_dequeueOutputBuffer(codec, &info, 10000);
                if (index >= 0) {
                    size_t capacity = 0;
                    uint8_t* output = AMediaCodec_getOutputBuffer(codec, static_cast<size_t>(index), &capacity);
                    static_cast<void>(capacity);
                    if (output && info.size > 0) {
                        if ((info.flags & AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG) != 0) {
                            g_codec_config = to_annex_b(output, static_cast<size_t>(info.size));
                            if (!g_codec_config.empty()) {
                                std::lock_guard<std::mutex> status_lock(g_status_mutex);
                                g_codec_name = codec_from_sps(g_codec_config);
                            }
                        } else {
                            publish_packet(output, static_cast<size_t>(info.size), info);
                        }
                    }
                    AMediaCodec_releaseOutputBuffer(codec, static_cast<size_t>(index), false);
                } else if (index == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
                    AMediaFormat* format = AMediaCodec_getOutputFormat(codec);
                    config.clear();
                    append_codec_config(format, "csd-0", config);
                    append_codec_config(format, "csd-1", config);
                    if (!config.empty()) {
                        g_codec_config = config;
                        std::lock_guard<std::mutex> status_lock(g_status_mutex);
                        g_codec_name = codec_from_sps(g_codec_config);
                    }
                    if (format) AMediaFormat_delete(format);
                    SIGNAL_LOGI("Signal encoder format ready: %s %dx%d", g_codec_name.c_str(), g_active_width, g_active_height);
                }
            }
        }

        static size_t yuv420_required_size(int stride, int slice_height) {
            const size_t y_size = static_cast<size_t>(stride) * static_cast<size_t>(slice_height);
            return y_size + y_size / 2;
        }

        static bool resolve_input_layout(size_t capacity, int width, int height, int reported_stride, int reported_slice_height, int& stride, int& slice_height) {
            if (reported_stride < width || reported_slice_height < height) return false;
            if ((reported_stride & 1) || (reported_slice_height & 1)) return false;
            if (yuv420_required_size(reported_stride, reported_slice_height) > capacity) return false;
            stride = reported_stride;
            slice_height = reported_slice_height;
            return true;
        }

        static bool configure_buffer_encoder(AMediaCodec*& codec, const capture_config& config, int& color_format, int& input_stride, int& input_slice_height, std::string& error) {
            const int candidates[] = {21, 19};
            std::string capacity_error;
            g_reserved_input_buffer_index.store(-1, std::memory_order_release);
            for (int candidate : candidates) {
                codec = AMediaCodec_createEncoderByType(active_mime());
                if (!codec) continue;
                AMediaFormat* format = AMediaFormat_new();
                if (!format) {
                    AMediaCodec_delete(codec);
                    codec = nullptr;
                    error = "AMediaFormat allocation failed";
                    return false;
                }
                AMediaFormat_setString(format, "mime", active_mime());
                AMediaFormat_setInt32(format, "width", config.width);
                AMediaFormat_setInt32(format, "height", config.height);
                AMediaFormat_setInt32(format, "bitrate", config.bitrate);
                AMediaFormat_setInt32(format, "frame-rate", config.fps);
                AMediaFormat_setInt32(format, "i-frame-interval", 1);
                AMediaFormat_setInt32(format, "color-format", candidate);
                AMediaFormat_setInt32(format, "color-standard", 1);
                AMediaFormat_setInt32(format, "color-range", 2);
                AMediaFormat_setInt32(format, "color-transfer", 3);
                AMediaFormat_setInt32(format, "stride", config.width);
                AMediaFormat_setInt32(format, "slice-height", config.height);
                AMediaFormat_setInt32(format, "priority", 0);
                media_status_t configured = AMediaCodec_configure(codec, format, nullptr, nullptr, AMEDIACODEC_CONFIGURE_FLAG_ENCODE);
                AMediaFormat_delete(format);
                if (configured != AMEDIA_OK) {
                    error = candidate == 21 ? "MediaCodec rejected YUV420 semi-planar input" : "MediaCodec rejected YUV420 planar input";
                    AMediaCodec_delete(codec);
                    codec = nullptr;
                    continue;
                }
                input_stride = config.width;
                input_slice_height = config.height;
                using get_input_format_fn = AMediaFormat* (*)(AMediaCodec*);
                auto get_input_format = reinterpret_cast<get_input_format_fn>(dlsym(RTLD_DEFAULT, "AMediaCodec_getInputFormat"));
                media_status_t started = AMediaCodec_start(codec);
                if (started != AMEDIA_OK) {
                    error = "MediaCodec rejected byte-buffer input while starting the encoder";
                    AMediaCodec_delete(codec);
                    codec = nullptr;
                    continue;
                }
                ssize_t input_index = AMediaCodec_dequeueInputBuffer(codec, 100000);
                if (input_index < 0) {
                    error = "MediaCodec started but did not provide an input buffer for YUV420 preflight";
                    AMediaCodec_stop(codec);
                    AMediaCodec_delete(codec);
                    codec = nullptr;
                    continue;
                }
                size_t capacity = 0;
                uint8_t* input_buffer = AMediaCodec_getInputBuffer(codec, static_cast<size_t>(input_index), &capacity);
                int reported_stride_value = 0;
                int reported_slice_value = 0;
                int reported_color_format = 0;
                bool has_reported_stride = false;
                bool has_reported_slice_height = false;
                AMediaFormat* input_format = get_input_format ? get_input_format(codec) : nullptr;
                if (input_format) {
                    has_reported_stride = AMediaFormat_getInt32(input_format, "stride", &reported_stride_value);
                    has_reported_slice_height = AMediaFormat_getInt32(input_format, "slice-height", &reported_slice_value);
                    AMediaFormat_getInt32(input_format, "color-format", &reported_color_format);
                    AMediaFormat_delete(input_format);
                }
                const bool color_format_matches = reported_color_format == 0 || reported_color_format == candidate;
                const bool layout_metadata_available = has_reported_stride && has_reported_slice_height;
                if (!layout_metadata_available && input_buffer && capacity == yuv420_required_size(config.width, config.height)) {
                    reported_stride_value = config.width;
                    reported_slice_value = config.height;
                }
                int resolved_stride = 0;
                int resolved_slice = 0;
                const bool layout_found = input_buffer && color_format_matches &&
                        (layout_metadata_available || capacity == yuv420_required_size(config.width, config.height)) &&
                        resolve_input_layout(capacity, config.width, config.height, reported_stride_value, reported_slice_value, resolved_stride, resolved_slice);
                if (!layout_found) {
                    std::ostringstream message;
                    message << "MediaCodec YUV420 input layout is invalid for " << (candidate == 21 ? "NV12" : "I420")
                            << ": buffer=" << (input_buffer ? "valid" : "null") << ", capacity=" << capacity
                            << ", reported_stride=" << reported_stride_value << ", reported_slice_height=" << reported_slice_value
                            << ", reported_color_format=" << reported_color_format
                            << ", layout_metadata_available=" << (layout_metadata_available ? "true" : "false")
                            << ", resolution=" << config.width << "x" << config.height;
                    capacity_error = message.str();
                    error = capacity_error;
                    AMediaCodec_stop(codec);
                    AMediaCodec_delete(codec);
                    codec = nullptr;
                    continue;
                }
                input_stride = resolved_stride;
                input_slice_height = resolved_slice;
                const size_t required = yuv420_required_size(input_stride, input_slice_height);
                color_format = candidate;
                g_reserved_input_buffer_index.store(input_index, std::memory_order_release);
                SIGNAL_LOGI("MediaCodec YUV420 input preflight passed: format=%s reported_format=%d capacity=%zu required=%zu stride=%d slice_height=%d", candidate == 21 ? "NV12" : "I420", reported_color_format, capacity, required, input_stride, input_slice_height);
                return true;
            }
            if (!capacity_error.empty()) error = capacity_error;
            if (error.empty()) error = std::string("No ") + (g_active_hevc.load() ? "H.265" : "H.264") + " encoder accepted YUV420 byte-buffer input";
            return false;
        }

        static inline uint8_t clamp_byte(int value) {
            return static_cast<uint8_t>(std::max(0, std::min(255, value)));
        }

        static bool convert_rgba_to_yuv420(const uint8_t* rgba, size_t rgba_size, int width, int height, int color_format, int stride, int slice_height, uint8_t* output, size_t output_size) {
            if (!rgba || !output || width <= 0 || height <= 0 || (width & 1) || (height & 1)) return false;
            if (stride < width || slice_height < height || (stride & 1) || (slice_height & 1)) return false;
            const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
            const size_t required_rgba = pixels * 4;
            const size_t y_size = static_cast<size_t>(stride) * static_cast<size_t>(slice_height);
            const size_t chroma_size = y_size / 4;
            const size_t required_yuv = y_size + y_size / 2;
            if (rgba_size < required_rgba || output_size < required_yuv) return false;
            std::memset(output, 0, required_yuv);
            uint8_t* y_plane = output;
            uint8_t* u_plane = nullptr;
            uint8_t* v_plane = nullptr;
            uint8_t* uv_plane = nullptr;
            if (color_format == 21) {
                uv_plane = output + y_size;
            } else if (color_format == 19) {
                u_plane = output + y_size;
                v_plane = u_plane + chroma_size;
            } else {
                return false;
            }
            for (int y = 0; y < height; ++y) {
                const uint8_t* src = rgba + static_cast<size_t>(y) * static_cast<size_t>(width) * 4;
                uint8_t* dst = y_plane + static_cast<size_t>(y) * static_cast<size_t>(stride);
                for (int x = 0; x < width; ++x) {
                    const int r = src[x * 4 + 0];
                    const int g = src[x * 4 + 1];
                    const int b = src[x * 4 + 2];
                    dst[x] = clamp_byte(((187 * r + 629 * g + 64 * b + 512) >> 10) + 16);
                }
            }
            for (int y = 0; y < height; y += 2) {
                for (int x = 0; x < width; x += 2) {
                    int r_sum = 0;
                    int g_sum = 0;
                    int b_sum = 0;
                    for (int oy = 0; oy < 2; ++oy) {
                        const uint8_t* src = rgba + (static_cast<size_t>(y + oy) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;
                        for (int ox = 0; ox < 2; ++ox) {
                            r_sum += src[ox * 4 + 0];
                            g_sum += src[ox * 4 + 1];
                            b_sum += src[ox * 4 + 2];
                        }
                    }
                    const int r = (r_sum + 2) >> 2;
                    const int g = (g_sum + 2) >> 2;
                    const int b = (b_sum + 2) >> 2;
                    const uint8_t u = clamp_byte(((-103 * r - 347 * g + 450 * b + 512) >> 10) + 128);
                    const uint8_t v = clamp_byte(((450 * r - 409 * g - 41 * b + 512) >> 10) + 128);
                    if (color_format == 21) {
                        const size_t offset = static_cast<size_t>(y / 2) * static_cast<size_t>(stride) + static_cast<size_t>(x);
                        uv_plane[offset] = u;
                        uv_plane[offset + 1] = v;
                    } else {
                        const size_t offset = static_cast<size_t>(y / 2) * static_cast<size_t>(stride / 2) + static_cast<size_t>(x / 2);
                        u_plane[offset] = u;
                        v_plane[offset] = v;
                    }
                }
            }
            return true;
        }

        static void codec_input_loop(AMediaCodec* codec) {
            int64_t last_pts = 0;
            bool error_cleared = false;
            while (g_input_thread_running.load(std::memory_order_acquire)) {
                raw_frame frame;
                {
                    std::unique_lock<std::mutex> lock(g_input_mutex);
                    g_input_cv.wait_for(lock, std::chrono::milliseconds(20), []() { return !g_input_queue.empty() || !g_input_thread_running.load(std::memory_order_acquire); });
                    if (!g_input_thread_running.load(std::memory_order_acquire)) break;
                    if (g_input_queue.empty()) continue;
                    while (g_input_queue.size() > 1) {
                        g_input_queue.pop_front();
                        g_dropped_input_frames.fetch_add(1, std::memory_order_relaxed);
                    }
                    frame = std::move(g_input_queue.front());
                    g_input_queue.pop_front();
                }
                ssize_t index = g_reserved_input_buffer_index.exchange(-1, std::memory_order_acq_rel);
                if (index < 0) index = AMediaCodec_dequeueInputBuffer(codec, 10000);
                if (index < 0) {
                    g_dropped_input_frames.fetch_add(1, std::memory_order_relaxed);
                    continue;
                }
                size_t capacity = 0;
                uint8_t* buffer = AMediaCodec_getInputBuffer(codec, static_cast<size_t>(index), &capacity);
                if (!buffer || capacity == 0) {
                    std::ostringstream message;
                    message << "MediaCodec returned no input buffer for index " << index;
                    set_error(message.str());
                    g_dropped_input_frames.fetch_add(1, std::memory_order_relaxed);
                    continue;
                }
                int stride = g_input_stride > 0 ? g_input_stride : g_active_width;
                int slice_height = g_input_slice_height > 0 ? g_input_slice_height : g_active_height;
                const size_t expected = yuv420_required_size(stride, slice_height);
                const int color_format = g_input_color_format.load(std::memory_order_acquire);
                const bool converted = capacity >= expected && convert_rgba_to_yuv420(frame.rgba.data(), frame.rgba.size(), g_active_width, g_active_height, color_format, stride, slice_height, buffer, capacity);
                if (!converted) {
                    std::ostringstream message;
                    message << "MediaCodec RGBA-to-YUV420 failed: capacity=" << capacity << ", required=" << expected
                            << ", rgba_size=" << frame.rgba.size() << ", expected_rgba="
                            << (static_cast<size_t>(g_active_width) * static_cast<size_t>(g_active_height) * 4)
                            << ", color_format=" << color_format << ", stride=" << stride
                            << ", slice_height=" << slice_height << ", resolution=" << g_active_width << "x" << g_active_height;
                    set_error(message.str());
                    g_dropped_input_frames.fetch_add(1, std::memory_order_relaxed);
                    const media_status_t released = AMediaCodec_queueInputBuffer(codec, static_cast<size_t>(index), 0, 0, static_cast<uint64_t>(std::max<int64_t>(1, frame.pts_us)), 0);
                    if (released != AMEDIA_OK) set_error("MediaCodec failed to release an input buffer after YUV420 conversion failed");
                    continue;
                }
                {
                    std::lock_guard<std::mutex> lock(g_input_mutex);
                    if (g_spare_rgba.empty()) g_spare_rgba.swap(frame.rgba);
                }
                int64_t pts = std::max<int64_t>(frame.pts_us, last_pts + 1);
                last_pts = pts;
                media_status_t queued = AMediaCodec_queueInputBuffer(codec, static_cast<size_t>(index), 0, expected, static_cast<uint64_t>(pts), 0);
                if (queued == AMEDIA_OK) {
                    g_submitted_input_frames.fetch_add(1, std::memory_order_relaxed);
                    if (!error_cleared) {
                        error_cleared = true;
                        set_error("");
                    }
                } else {
                    set_error("MediaCodec rejected a queued YUV420 input frame");
                    g_dropped_input_frames.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }

        static void codec_init_worker() {
            capture_config config;
            {
                std::lock_guard<std::mutex> lock(g_config_mutex);
                config = g_config;
            }
            g_active_hevc.store(g_prefer_hevc.load());
            {
                std::lock_guard<std::mutex> lock(g_status_mutex);
                g_codec_name = g_active_hevc.load() ? "hev1.1.6.L153.B0" : "avc1.42e01f";
            }
            g_codec_config.clear();
            AMediaCodec* codec = nullptr;
            ANativeWindow* window = nullptr;
            if (config.buffer_input) {
                int color_format = 21;
                int input_stride = config.width;
                int input_slice_height = config.height;
                std::string error;
                if (!configure_buffer_encoder(codec, config, color_format, input_stride, input_slice_height, error)) {
                    if (g_active_hevc.load()) {
                        g_prefer_hevc.store(false);
                        codec_init_worker();
                        return;
                    }
                    set_error(error);
                    g_capture_enabled.store(false, std::memory_order_release);
                    g_media_state.store(3, std::memory_order_release);
                    return;
                }
                g_input_color_format.store(color_format, std::memory_order_release);
                g_input_stride = input_stride;
                g_input_slice_height = input_slice_height;
            } else {
                codec = AMediaCodec_createEncoderByType(active_mime());
                if (!codec) {
                    if (g_active_hevc.load()) {
                        g_prefer_hevc.store(false);
                        codec_init_worker();
                        return;
                    }
                    set_error(std::string("MediaCodec ") + (g_active_hevc.load() ? "H.265" : "H.264") + " encoder is unavailable");
                    g_capture_enabled.store(false, std::memory_order_release);
                    g_media_state.store(3, std::memory_order_release);
                    return;
                }
                AMediaFormat* format = AMediaFormat_new();
                if (!format) {
                    AMediaCodec_delete(codec);
                    set_error("AMediaFormat allocation failed");
                    g_capture_enabled.store(false, std::memory_order_release);
                    g_media_state.store(3, std::memory_order_release);
                    return;
                }
                AMediaFormat_setString(format, "mime", active_mime());
                AMediaFormat_setInt32(format, "width", config.width);
                AMediaFormat_setInt32(format, "height", config.height);
                AMediaFormat_setInt32(format, "bitrate", config.bitrate);
                AMediaFormat_setInt32(format, "frame-rate", config.fps);
                AMediaFormat_setInt32(format, "i-frame-interval", 1);
                AMediaFormat_setInt32(format, "color-format", 0x7F000789);
                AMediaFormat_setInt32(format, "color-standard", 1);
                AMediaFormat_setInt32(format, "color-range", 2);
                AMediaFormat_setInt32(format, "color-transfer", 3);
                AMediaFormat_setInt32(format, "priority", 0);
                media_status_t configured = AMediaCodec_configure(codec, format, nullptr, nullptr, AMEDIACODEC_CONFIGURE_FLAG_ENCODE);
                AMediaFormat_delete(format);
                if (configured != AMEDIA_OK) {
                    AMediaCodec_delete(codec);
                    if (g_active_hevc.load()) {
                        g_prefer_hevc.store(false);
                        codec_init_worker();
                        return;
                    }
                    set_error(std::string("MediaCodec could not configure an ") + (g_active_hevc.load() ? "H.265" : "H.264") + " surface encoder");
                    g_capture_enabled.store(false, std::memory_order_release);
                    g_media_state.store(3, std::memory_order_release);
                    return;
                }
                if (AMediaCodec_createInputSurface(codec, &window) != AMEDIA_OK || !window) {
                    AMediaCodec_delete(codec);
                    if (g_active_hevc.load()) {
                        g_prefer_hevc.store(false);
                        codec_init_worker();
                        return;
                    }
                    set_error("MediaCodec input surface creation failed");
                    g_capture_enabled.store(false, std::memory_order_release);
                    g_media_state.store(3, std::memory_order_release);
                    return;
                }
                if (AMediaCodec_start(codec) != AMEDIA_OK) {
                    ANativeWindow_release(window);
                    AMediaCodec_delete(codec);
                    if (g_active_hevc.load()) {
                        g_prefer_hevc.store(false);
                        codec_init_worker();
                        return;
                    }
                    set_error("MediaCodec encoder failed to start");
                    g_capture_enabled.store(false, std::memory_order_release);
                    g_media_state.store(3, std::memory_order_release);
                    return;
                }
            }
            {
                std::lock_guard<std::mutex> lock(g_codec_mutex);
                g_codec = codec;
                g_encoder_window = window;
            }
            set_error("");
            g_codec_thread_running.store(true, std::memory_order_release);
            g_codec_thread = std::thread(codec_drain_loop, codec);
            g_codec_thread.detach();
            if (config.buffer_input) {
                g_input_thread_running.store(true, std::memory_order_release);
                std::thread(codec_input_loop, codec).detach();
            }
            g_media_state.store(2, std::memory_order_release);
            SIGNAL_LOGI("Signal MediaCodec %s encoder started: %dx%d at %d fps, %d bps, input=%s", g_active_hevc.load() ? "H.265" : "H.264", config.width, config.height, config.fps, config.bitrate, config.buffer_input ? "YUV420 buffers" : "surface");
        }

        static GLuint compile_shader(GLenum type, const char* source) {
            GLuint shader = glCreateShader(type);
            if (!shader) return 0;
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            GLint compiled = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
            if (!compiled) {
                glDeleteShader(shader);
                return 0;
            }
            return shader;
        }

        static GLuint create_encoder_program() {
            static const char* vertex_source = "#version 300 es\nlayout(location=0) in vec2 a_position;\nlayout(location=1) in vec2 a_uv;\nout vec2 v_uv;\nvoid main(){gl_Position=vec4(a_position,0.0,1.0);v_uv=a_uv;}\n";
            static const char* fragment_source = "#version 300 es\nprecision mediump float;\nin vec2 v_uv;\nuniform sampler2D u_texture;\nout vec4 out_color;\nvoid main(){out_color=texture(u_texture,v_uv);}\n";
            GLuint vertex = compile_shader(GL_VERTEX_SHADER, vertex_source);
            GLuint fragment = compile_shader(GL_FRAGMENT_SHADER, fragment_source);
            if (!vertex || !fragment) {
                if (vertex) glDeleteShader(vertex);
                if (fragment) glDeleteShader(fragment);
                return 0;
            }
            GLuint program = glCreateProgram();
            glAttachShader(program, vertex);
            glAttachShader(program, fragment);
            glLinkProgram(program);
            glDeleteShader(vertex);
            glDeleteShader(fragment);
            GLint linked = 0;
            glGetProgramiv(program, GL_LINK_STATUS, &linked);
            if (!linked) {
                glDeleteProgram(program);
                return 0;
            }
            return program;
        }

        static void save_gl_state(gl_state& state);
        static void restore_gl_state(const gl_state& state);

        static bool create_gl_resources(EGLDisplay display, EGLContext game_context, EGLSurface game_draw, EGLSurface game_read, int source_width, int source_height) {
            EGLint config_id = 0;
            EGLint client_version = 0;
            if (!eglQueryContext(display, game_context, EGL_CONFIG_ID, &config_id) ||
                !eglQueryContext(display, game_context, EGL_CONTEXT_CLIENT_VERSION, &client_version)) {
                set_error("Could not inspect the current EGL context");
                return false;
            }
            if (client_version < 3) {
                set_error("Signal capture requires the Unity OpenGL ES 3 backend");
                return false;
            }
            gl_state state;
            save_gl_state(state);
            EGLConfig game_config = nullptr;
            EGLint config_count = 0;
            const EGLint game_config_attributes[] = {EGL_CONFIG_ID, config_id, EGL_NONE};
            if (!eglChooseConfig(display, game_config_attributes, &game_config, 1, &config_count) || config_count != 1) {
                restore_gl_state(state);
                set_error("Could not resolve the game's EGLConfig");
                return false;
            }
            EGLint recordable = EGL_FALSE;
            eglGetConfigAttrib(display, game_config, EGL_RECORDABLE_ANDROID, &recordable);
            EGLSurface encoder_surface = EGL_NO_SURFACE;
            if (recordable == EGL_TRUE) encoder_surface = eglCreateWindowSurface(display, game_config, g_encoder_window, nullptr);
            EGLContext encoder_context = game_context;
            bool separate_context = false;
            if (encoder_surface == EGL_NO_SURFACE) {
                const EGLint encoder_attributes[] = {
                        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
                        EGL_RED_SIZE, 8,
                        EGL_GREEN_SIZE, 8,
                        EGL_BLUE_SIZE, 8,
                        EGL_ALPHA_SIZE, 8,
                        EGL_RECORDABLE_ANDROID, EGL_TRUE,
                        EGL_NONE
                };
                EGLConfig encoder_config = nullptr;
                EGLint encoder_config_count = 0;
                if (!eglChooseConfig(display, encoder_attributes, &encoder_config, 1, &encoder_config_count) || encoder_config_count == 0) {
                    restore_gl_state(state);
                    set_error("No recordable EGLConfig supports OpenGL ES 3");
                    return false;
                }
                const EGLint context_attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
                encoder_context = eglCreateContext(display, encoder_config, game_context, context_attributes);
                if (encoder_context == EGL_NO_CONTEXT) {
                    restore_gl_state(state);
                    set_error("Could not create a shared EGL encoder context");
                    return false;
                }
                encoder_surface = eglCreateWindowSurface(display, encoder_config, g_encoder_window, nullptr);
                if (encoder_surface == EGL_NO_SURFACE) {
                    eglDestroyContext(display, encoder_context);
                    restore_gl_state(state);
                    set_error("Could not create the MediaCodec EGL window surface");
                    return false;
                }
                separate_context = true;
            }
            GLuint texture = 0;
            GLuint framebuffer = 0;
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, source_width, source_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glGenFramebuffers(1, &framebuffer);
            glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
            GLenum framebuffer_status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
            restore_gl_state(state);
            if (!texture || !framebuffer || framebuffer_status != GL_FRAMEBUFFER_COMPLETE) {
                if (framebuffer) glDeleteFramebuffers(1, &framebuffer);
                if (texture) glDeleteTextures(1, &texture);
                if (separate_context) eglDestroyContext(display, encoder_context);
                eglDestroySurface(display, encoder_surface);
                set_error("Could not create the Signal capture framebuffer");
                return false;
            }
            if (!eglMakeCurrent(display, encoder_surface, encoder_surface, encoder_context)) {
                if (separate_context) eglDestroyContext(display, encoder_context);
                eglDestroySurface(display, encoder_surface);
                eglMakeCurrent(display, game_draw, game_read, game_context);
                glDeleteFramebuffers(1, &framebuffer);
                glDeleteTextures(1, &texture);
                restore_gl_state(state);
                set_error("Could not make the MediaCodec EGL surface current");
                return false;
            }
            GLuint program = create_encoder_program();
            GLuint vao = 0;
            GLuint vbo = 0;
            if (program) {
                const GLfloat vertices[] = {
                        -1.0f, -1.0f, 0.0f, 0.0f,
                        1.0f, -1.0f, 1.0f, 0.0f,
                        -1.0f,  1.0f, 0.0f, 1.0f,
                        1.0f,  1.0f, 1.0f, 1.0f
                };
                glGenVertexArrays(1, &vao);
                glBindVertexArray(vao);
                glGenBuffers(1, &vbo);
                glBindBuffer(GL_ARRAY_BUFFER, vbo);
                glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
                glEnableVertexAttribArray(0);
                glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), reinterpret_cast<void*>(0));
                glEnableVertexAttribArray(1);
                glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), reinterpret_cast<void*>(2 * sizeof(GLfloat)));
            }
            GLint sampler = program ? glGetUniformLocation(program, "u_texture") : -1;
            eglMakeCurrent(display, game_draw, game_read, game_context);
            restore_gl_state(state);
            if (!program || !vao || !vbo) {
                if (separate_context) {
                    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
                    eglDestroyContext(display, encoder_context);
                    eglMakeCurrent(display, game_draw, game_read, game_context);
                } else {
                    glDeleteProgram(program);
                    if (vao) glDeleteVertexArrays(1, &vao);
                    if (vbo) glDeleteBuffers(1, &vbo);
                }
                glDeleteFramebuffers(1, &framebuffer);
                glDeleteTextures(1, &texture);
                eglDestroySurface(display, encoder_surface);
                set_error("Could not create the Signal encoder shader resources");
                return false;
            }
            g_egl_display = display;
            g_game_context = game_context;
            g_game_draw_surface = game_draw;
            g_game_read_surface = game_read;
            g_encoder_context = encoder_context;
            g_encoder_surface = encoder_surface;
            g_separate_encoder_context = separate_context;
            g_capture_texture = texture;
            g_capture_fbo = framebuffer;
            g_capture_source_width = source_width;
            g_capture_source_height = source_height;
            g_encoder_program = program;
            g_encoder_vao = vao;
            g_encoder_vbo = vbo;
            g_encoder_sampler = sampler;
            g_presentation_time = reinterpret_cast<egl_presentation_time_fn>(eglGetProcAddress("eglPresentationTimeANDROID"));
            SIGNAL_LOGI("Signal GLES capture initialized; EGL recordable config=%d separate_context=%d", recordable == EGL_TRUE, separate_context);
            set_error("");
            return true;
        }

        static void save_gl_state(gl_state& state) {
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &state.read_framebuffer);
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &state.draw_framebuffer);
            glGetIntegerv(GL_VIEWPORT, state.viewport);
            glGetIntegerv(GL_CURRENT_PROGRAM, &state.program);
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &state.vao);
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &state.array_buffer);
            glGetIntegerv(GL_ACTIVE_TEXTURE, &state.active_texture);
            glActiveTexture(GL_TEXTURE0);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &state.texture_2d);
            state.blend = glIsEnabled(GL_BLEND);
            state.depth = glIsEnabled(GL_DEPTH_TEST);
            state.cull = glIsEnabled(GL_CULL_FACE);
            state.scissor = glIsEnabled(GL_SCISSOR_TEST);
            state.stencil = glIsEnabled(GL_STENCIL_TEST);
            state.rasterizer_discard = glIsEnabled(GL_RASTERIZER_DISCARD);
            glGetBooleanv(GL_COLOR_WRITEMASK, state.color_mask);
            glGetFloatv(GL_COLOR_CLEAR_VALUE, state.clear_color);
        }

        static void restore_gl_state(const gl_state& state) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(state.read_framebuffer));
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(state.draw_framebuffer));
            glViewport(state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
            glUseProgram(static_cast<GLuint>(state.program));
            glBindVertexArray(static_cast<GLuint>(state.vao));
            glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(state.array_buffer));
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(state.texture_2d));
            glActiveTexture(static_cast<GLenum>(state.active_texture));
            if (state.blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
            if (state.depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
            if (state.cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
            if (state.scissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
            if (state.stencil) glEnable(GL_STENCIL_TEST); else glDisable(GL_STENCIL_TEST);
            if (state.rasterizer_discard) glEnable(GL_RASTERIZER_DISCARD); else glDisable(GL_RASTERIZER_DISCARD);
            glColorMask(state.color_mask[0], state.color_mask[1], state.color_mask[2], state.color_mask[3]);
            glClearColor(state.clear_color[0], state.clear_color[1], state.clear_color[2], state.clear_color[3]);
        }

        static int64_t monotonic_time_ns() {
            return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        static void capture_frame(EGLDisplay display, EGLSurface game_surface) {
            if (!g_capture_enabled.load(std::memory_order_acquire) || g_media_state.load(std::memory_order_acquire) != 2) return;
            using frame_gate = signal_timing::texture_frame_gate;
            if (!frame_gate::may_capture(g_texture_frame_gate.snapshot())) {
                g_texture_idle_swaps.fetch_add(1, std::memory_order_relaxed);
                return;
            }
            std::lock_guard<std::mutex> render_lock(g_render_mutex);
            if (!g_capture_enabled.load(std::memory_order_acquire)) return;
            const auto available_frame = g_texture_frame_gate.snapshot();
            if (!frame_gate::may_capture(available_frame)) {
                g_texture_idle_swaps.fetch_add(1, std::memory_order_relaxed);
                return;
            }
            const auto now = std::chrono::steady_clock::now();
            const bool frame_gated = frame_gate::gated(available_frame);
            if (frame_gated ? !g_capture_cadence.due(now, g_active_fps)
                            : !g_legacy_capture_interval.due(now, g_active_fps)) return;
            EGLContext game_context = eglGetCurrentContext();
            EGLSurface game_draw = eglGetCurrentSurface(EGL_DRAW);
            EGLSurface game_read = eglGetCurrentSurface(EGL_READ);
            if (game_context == EGL_NO_CONTEXT || game_draw == EGL_NO_SURFACE) return;
            const bool external_source = g_external_source.load(std::memory_order_acquire);
            const GLuint external_texture = g_external_texture.load(std::memory_order_acquire);
            EGLint source_width = external_source ? g_external_width.load(std::memory_order_acquire) : 0;
            EGLint source_height = external_source ? g_external_height.load(std::memory_order_acquire) : 0;
            if ((!external_source && (!eglQuerySurface(display, game_surface, EGL_WIDTH, &source_width) || !eglQuerySurface(display, game_surface, EGL_HEIGHT, &source_height))) || source_width <= 0 || source_height <= 0) return;
            if (external_source && (!external_texture || !glIsTexture(external_texture))) {
                set_error("The selected Unity Camera RenderTexture is no longer available; camera capture was stopped to avoid sampling a stale GL texture");
                g_capture_enabled.store(false, std::memory_order_release);
                g_texture_frame_gate.reset(false);
                g_external_source.store(false, std::memory_order_release);
                g_external_texture.store(0, std::memory_order_release);
                g_external_width.store(0, std::memory_order_release);
                g_external_height.store(0, std::memory_order_release);
                g_video_cv.notify_all();
                return;
            }
            if (g_encoder_surface == EGL_NO_SURFACE) {
                if (g_last_gl_init_attempt.time_since_epoch().count() != 0 && now - g_last_gl_init_attempt < std::chrono::seconds(1)) return;
                g_last_gl_init_attempt = now;
                if (!create_gl_resources(display, game_context, game_draw, game_read, source_width, source_height)) return;
            }
            if (display != g_egl_display || game_context != g_game_context || game_surface != g_game_draw_surface) {
                set_error("Unity recreated its EGL context or surface; restart the game before using Signal again");
                return;
            }
            gl_state state;
            save_gl_state(state);
            if (!external_source) {
                if (source_width != g_capture_source_width || source_height != g_capture_source_height) {
                    glBindTexture(GL_TEXTURE_2D, g_capture_texture);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, source_width, source_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                    glBindFramebuffer(GL_FRAMEBUFFER, g_capture_fbo);
                    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_capture_texture, 0);
                    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                        restore_gl_state(state);
                        set_error("Could not resize the Signal capture framebuffer to the current EGL surface dimensions");
                        return;
                    }
                    g_capture_source_width = source_width;
                    g_capture_source_height = source_height;
                }
                glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_capture_fbo);
                glBlitFramebuffer(0, 0, source_width, source_height, 0, 0, source_width, source_height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            }
            GLsync fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            glFlush();
            if (!eglMakeCurrent(display, g_encoder_surface, g_encoder_surface, g_encoder_context)) {
                eglMakeCurrent(display, game_draw, game_read, game_context);
                if (fence) glDeleteSync(fence);
                restore_gl_state(state);
                set_error("Could not switch to the Signal encoder surface");
                return;
            }
            if (fence) glWaitSync(fence, 0, GL_TIMEOUT_IGNORED);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            const float source_aspect = static_cast<float>(source_width) / static_cast<float>(source_height);
            const float target_aspect = static_cast<float>(g_active_width) / static_cast<float>(g_active_height);
            int output_width = g_active_width;
            int output_height = g_active_height;
            if (source_aspect > target_aspect) output_height = static_cast<int>(g_active_width / source_aspect);
            else output_width = static_cast<int>(g_active_height * source_aspect);
            const int output_x = (g_active_width - output_width) / 2;
            const int output_y = (g_active_height - output_height) / 2;
            glViewport(0, 0, g_active_width, g_active_height);
            glDisable(GL_BLEND);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_CULL_FACE);
            glDisable(GL_SCISSOR_TEST);
            glDisable(GL_STENCIL_TEST);
            glDisable(GL_RASTERIZER_DISCARD);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            glViewport(output_x, output_y, output_width, output_height);
            glUseProgram(g_encoder_program);
            glBindVertexArray(g_encoder_vao);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, external_source ? external_texture : g_capture_texture);
            glUniform1i(g_encoder_sampler, 0);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            if (g_presentation_time) g_presentation_time(display, g_encoder_surface, monotonic_time_ns());
            g_inside_capture = true;
            const bool submitted = g_original_swap_buffers && g_original_swap_buffers(display, g_encoder_surface) == EGL_TRUE;
            g_inside_capture = false;
            eglMakeCurrent(display, game_draw, game_read, game_context);
            if (fence) glDeleteSync(fence);
            restore_gl_state(state);
            if (frame_gated) {
                g_capture_cadence.advance(now, g_active_fps);
                if (!submitted) return;
                g_texture_frame_gate.consumed(available_frame);
                g_texture_frames_submitted.fetch_add(1, std::memory_order_relaxed);
            } else {
                g_legacy_capture_interval.advance(now);
            }
            g_frame_counter.fetch_add(1, std::memory_order_relaxed);
        }

        static EGLBoolean hooked_egl_swap_buffers(EGLDisplay display, EGLSurface surface) {
            if (g_original_swap_buffers && !g_inside_capture) capture_frame(display, surface);
            return g_original_swap_buffers ? g_original_swap_buffers(display, surface) : EGL_FALSE;
        }

        static void install_hook_worker() {
            for (int attempt = 0; attempt < 120 && !g_hook_installed.load(std::memory_order_acquire); ++attempt) {
                void* target = dlsym(RTLD_DEFAULT, "eglSwapBuffers");
                if (!target) {
                    void* egl_handle = dlopen("libEGL.so", RTLD_NOW | RTLD_LOCAL);
                    if (egl_handle) target = dlsym(egl_handle, "eglSwapBuffers");
                }
                if (target && DobbyHook(target, reinterpret_cast<dobby_dummy_func_t>(hooked_egl_swap_buffers), reinterpret_cast<dobby_dummy_func_t*>(&g_original_swap_buffers)) == RT_SUCCESS) {
                    g_hook_installed.store(true, std::memory_order_release);
                    SIGNAL_LOGI("Signal eglSwapBuffers hook installed at %p", target);
                    return;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
            }
            if (!g_hook_installed.load()) {
                set_error("eglSwapBuffers hook was not found; the game may be using Vulkan instead of OpenGL ES");
                SIGNAL_LOGW("Signal could not install eglSwapBuffers hook");
            }
        }

    }

    void install_hook() {
        static std::once_flag once;
        std::call_once(once, []() {
            std::thread(install_hook_worker).detach();
        });
    }

    static bool start_internal(int width, int height, int fps, int bitrate, uint32_t texture, int source_width, int source_height, bool external_source, bool buffer_input, bool fresh_frames, std::string& error) {
        if (external_source && (!texture || source_width <= 0 || source_height <= 0)) {
            error = "The Unity Camera returned an invalid GLES texture handle or dimensions";
            return false;
        }
        std::lock_guard<std::mutex> session_lock(g_session_mutex);
        width = std::max(320, std::min(1920, width));
        height = std::max(180, std::min(1080, height));
        width &= ~1;
        height &= ~1;
        fps = std::max(5, std::min(60, fps));
        bitrate = std::max(1000000, std::min(30000000, bitrate));
        {
            std::lock_guard<std::mutex> lock(g_config_mutex);
            if (g_media_state.load(std::memory_order_acquire) == 0) {
                g_config.width = width;
                g_config.height = height;
                g_config.fps = fps;
                g_config.bitrate = bitrate;
                g_config.buffer_input = buffer_input;
                g_active_width = width;
                g_active_height = height;
                g_active_fps = fps;
                g_active_bitrate = bitrate;
            } else if (g_active_width != width || g_active_height != height || g_active_fps != fps || g_active_bitrate != bitrate || g_config.buffer_input != buffer_input) {
                error = "The encoder is already initialized with different resolution, FPS, bitrate or input mode; restart the game to change encoder settings";
                return false;
            }
        }
        g_capture_enabled.store(false, std::memory_order_release);
        clear_game_capture_timing();
        {
            std::lock_guard<std::mutex> render_lock(g_render_mutex);
            g_capture_cadence.reset();
            g_legacy_capture_interval.reset();
            g_texture_frame_gate.reset(external_source && fresh_frames);
            g_external_texture.store(external_source ? static_cast<GLuint>(texture) : 0, std::memory_order_release);
            g_external_width.store(external_source ? source_width : 0, std::memory_order_release);
            g_external_height.store(external_source ? source_height : 0, std::memory_order_release);
            g_external_source.store(external_source, std::memory_order_release);
        }
        g_buffer_input_mode.store(buffer_input, std::memory_order_release);
        if (!buffer_input) install_hook();
        int expected = 0;
        if (g_media_state.compare_exchange_strong(expected, 1, std::memory_order_acq_rel)) {
            std::thread(codec_init_worker).detach();
        }
        if (g_media_state.load(std::memory_order_acquire) == 3) {
            std::lock_guard<std::mutex> render_lock(g_render_mutex);
            g_texture_frame_gate.reset(false);
            g_external_source.store(false, std::memory_order_release);
            g_external_texture.store(0, std::memory_order_release);
            g_external_width.store(0, std::memory_order_release);
            g_external_height.store(0, std::memory_order_release);
            error = get_error();
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(g_video_mutex);
            g_video_queue.clear();
            g_video_queue_bytes = 0;
        }
        {
            std::lock_guard<std::mutex> lock(g_input_mutex);
            g_input_queue.clear();
        }
        set_error("");
        g_capture_enabled.store(true, std::memory_order_release);
        error.clear();
        return true;
    }

    bool start(int width, int height, int fps, int bitrate, std::string& error) {
        return start_internal(width, height, fps, bitrate, 0, 0, 0, false, false, false, error);
    }

bool start_texture(uint32_t texture, int source_width, int source_height, int width, int height, int fps, int bitrate, std::string& error, bool fresh_frames) {
    return start_internal(width, height, fps, bitrate, texture, source_width, source_height, true, false, fresh_frames, error);
}

bool publish_render_texture_frame() {
    if (!g_capture_enabled.load(std::memory_order_acquire) || g_media_state.load(std::memory_order_acquire) != 2) return false;
    using result = signal_timing::texture_frame_gate::publish_result;
    const auto published = g_texture_frame_gate.publish();
    if (published == result::inactive) return false;
    g_texture_frames_published.fetch_add(1, std::memory_order_relaxed);
    if (published == result::coalesced) g_texture_frames_coalesced.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool report_game_capture_timing(double game_fps, double baseline_fps, double capture_fps, std::string_view state) {
    auto valid_fps = [](double value) { return value == -1 || (std::isfinite(value) && value >= 0 && value <= 1000); };
    if (!valid_fps(game_fps) || !valid_fps(baseline_fps) || !valid_fps(capture_fps) || capture_fps < 0 ||
        state.empty() || state.size() > 32 ||
        !std::all_of(state.begin(), state.end(), [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
        })) return false;
    std::lock_guard<std::mutex> lock(g_game_timing_mutex);
    if (!g_capture_enabled.load(std::memory_order_acquire)) return false;
    g_game_timing = {game_fps, baseline_fps, capture_fps, std::string(state)};
    return true;
}

bool start_buffer(int width, int height, int fps, int bitrate, std::string& error) {
    return start_internal(width, height, fps, bitrate, 0, width, height, false, true, false, error);
}

bool submit_rgba(const uint8_t* data, size_t size, int width, int height, bool flip_vertical) {
    if (!data || !g_capture_enabled.load(std::memory_order_acquire) || !g_buffer_input_mode.load(std::memory_order_acquire)) return false;
    if (width != g_active_width || height != g_active_height) return false;
    const size_t expected = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    if (size < expected) return false;
    raw_frame frame;
    {
        std::lock_guard<std::mutex> lock(g_input_mutex);
        g_spare_rgba.swap(frame.rgba);
    }
    frame.rgba.resize(expected);
    if (flip_vertical) {
        const size_t stride = static_cast<size_t>(width) * 4;
        for (int row = 0; row < height; ++row) {
            const size_t source_offset = static_cast<size_t>(height - 1 - row) * stride;
            const size_t target_offset = static_cast<size_t>(row) * stride;
            std::memcpy(frame.rgba.data() + target_offset, data + source_offset, stride);
        }
    } else {
        std::memcpy(frame.rgba.data(), data, expected);
    }
    frame.pts_us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    {
        std::lock_guard<std::mutex> lock(g_input_mutex);
        while (!g_input_queue.empty()) {
            g_input_queue.pop_front();
            g_dropped_input_frames.fetch_add(1, std::memory_order_relaxed);
        }
        g_input_queue.push_back(std::move(frame));
    }
    g_frame_counter.fetch_add(1, std::memory_order_relaxed);
    g_input_cv.notify_one();
    return true;
}

void report_error(const std::string& error) {
    set_error(error);
}

bool encoder_ready() {
    return g_media_state.load(std::memory_order_acquire) == 2;
}

int encoder_state() {
    return g_media_state.load(std::memory_order_acquire);
}

std::string codec_name() {
    std::lock_guard<std::mutex> lock(g_status_mutex);
    return g_codec_name;
}

bool buffer_input_mode() {
    return g_buffer_input_mode.load(std::memory_order_acquire);
}

std::string last_error() {
    return get_error();
}

uint64_t submitted_input_frames() {
    return g_submitted_input_frames.load(std::memory_order_relaxed);
}

uint64_t dropped_input_frames() {
    return g_dropped_input_frames.load(std::memory_order_relaxed);
}

uint64_t captured_frames() {
    return g_frame_counter.load(std::memory_order_relaxed);
}

bool hook_installed() {
    return g_hook_installed.load(std::memory_order_acquire);
}

void stop() {
    std::lock_guard<std::mutex> session_lock(g_session_mutex);
    g_capture_enabled.store(false, std::memory_order_release);
    clear_game_capture_timing();
    {
        std::lock_guard<std::mutex> render_lock(g_render_mutex);
        g_capture_cadence.reset();
        g_legacy_capture_interval.reset();
        g_texture_frame_gate.reset(false);
        g_external_source.store(false, std::memory_order_release);
        g_external_texture.store(0, std::memory_order_release);
        g_external_width.store(0, std::memory_order_release);
        g_external_height.store(0, std::memory_order_release);
    }
    {
        std::lock_guard<std::mutex> lock(g_input_mutex);
        g_input_queue.clear();
        std::vector<uint8_t>().swap(g_spare_rgba);
    }
    g_input_cv.notify_all();
    g_video_cv.notify_all();
}

bool enabled() {
    return g_capture_enabled.load(std::memory_order_acquire);
}

void set_hevc(bool enabled) {
    g_prefer_hevc.store(enabled);
}

bool wait_next(uint64_t after, encoded_packet& packet, int timeout_ms) {
    std::unique_lock<std::mutex> lock(g_video_mutex);
    auto find_packet = [&]() -> std::deque<video_record>::iterator {
        if (g_video_queue.empty()) return g_video_queue.end();
        if (after == 0) {
            for (auto it = g_video_queue.rbegin(); it != g_video_queue.rend(); ++it) {
                if (it->packet.keyframe) return std::prev(it.base());
            }
            return g_video_queue.end();
        }
        auto first = std::find_if(g_video_queue.begin(), g_video_queue.end(), [&](const video_record& item) { return item.packet.id > after; });
        if (first == g_video_queue.end()) return first;
        const auto pending_count = static_cast<size_t>(std::distance(first, g_video_queue.end()));
        if (pending_count > 15) {
            for (auto it = g_video_queue.rbegin(); it != g_video_queue.rend(); ++it) {
                if (it->packet.id > after && it->packet.keyframe) return std::prev(it.base());
            }
        }
        if (first->packet.id > after + 1 && !first->packet.keyframe) {
            auto keyframe = std::find_if(first, g_video_queue.end(), [](const video_record& item) { return item.packet.keyframe; });
            return keyframe;
        }
        return first;
    };
    if (!g_video_cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [&]() { return find_packet() != g_video_queue.end() || !g_capture_enabled.load(); })) return false;
    auto found = find_packet();
    if (found == g_video_queue.end()) return false;
    packet = found->packet;
    packet.discontinuity = packet.id > after + 1 && after != 0;
    if (after == 0) packet.discontinuity = true;
    return true;
}

std::string status_json() {
    std::ostringstream output;
    std::string codec_name;
    {
        std::lock_guard<std::mutex> lock(g_status_mutex);
        codec_name = g_codec_name;
    }
    int width = 0;
    int height = 0;
    int fps = 0;
    int bitrate = 0;
    {
        std::lock_guard<std::mutex> lock(g_config_mutex);
        width = g_active_width;
        height = g_active_height;
        fps = g_active_fps;
        bitrate = g_active_bitrate;
    }
    const auto frame_gate = g_texture_frame_gate.snapshot();
    const bool frame_gated = g_capture_enabled.load() && signal_timing::texture_frame_gate::gated(frame_gate);
    output << "{\"enabled\":" << (g_capture_enabled.load() ? "true" : "false")
           << ",\"hook_installed\":" << (g_hook_installed.load() ? "true" : "false")
           << ",\"encoder_ready\":" << (g_media_state.load() == 2 ? "true" : "false")
           << ",\"encoder_state\":" << g_media_state.load()
           << ",\"codec\":\"" << codec_name << "\""
           << ",\"input_mode\":\"" << (g_buffer_input_mode.load() ? "yuv420_byte_buffer" : "surface") << "\""
           << ",\"submitted_input_frames\":" << g_submitted_input_frames.load()
           << ",\"dropped_input_frames\":" << g_dropped_input_frames.load()
           << ",\"width\":" << width
           << ",\"height\":" << height
           << ",\"fps_target\":" << fps
           << ",\"bitrate\":" << bitrate
           << ",\"source_mode\":\"" << (!g_capture_enabled.load() ? "none" : (g_buffer_input_mode.load() ? "rgba_byte_buffer" : (g_external_source.load() ? "unity_camera_render_texture" : "screen_framebuffer_legacy"))) << "\""
           << ",\"source_width\":" << (g_external_source.load() ? g_external_width.load() : 0)
           << ",\"source_height\":" << (g_external_source.load() ? g_external_height.load() : 0)
           << ",\"captured_frames\":" << g_frame_counter.load()
           << ",\"texture_frame_gated\":" << (frame_gated ? "true" : "false")
           << ",\"texture_frame_pending\":" << (frame_gated && signal_timing::texture_frame_gate::pending(frame_gate) ? "true" : "false")
           << ",\"texture_frames_published\":" << g_texture_frames_published.load()
           << ",\"texture_frames_coalesced\":" << g_texture_frames_coalesced.load()
           << ",\"texture_frames_submitted\":" << g_texture_frames_submitted.load()
           << ",\"texture_idle_swaps\":" << g_texture_idle_swaps.load()
           << ",\"queued_frames\":";
    {
        std::lock_guard<std::mutex> lock(g_video_mutex);
        output << g_video_queue.size();
    }
    game_capture_timing timing;
    {
        std::lock_guard<std::mutex> lock(g_game_timing_mutex);
        if (g_capture_enabled.load(std::memory_order_acquire)) timing = g_game_timing;
    }
    const auto write_rate = [&](const char* name, double value) {
        output << ",\"" << name << "\":";
        if (value >= 0) output << value;
        else output << "null";
    };
    write_rate("game_update_fps", timing.game_fps);
    write_rate("baseline_game_fps", timing.baseline_fps);
    write_rate("effective_capture_fps", timing.capture_fps);
    output << ",\"game_protection_state\":";
    if (timing.state.empty()) output << "null";
    else output << '\"' << timing.state << '\"';
    output << ",\"queued_input_frames\":";
    {
        std::lock_guard<std::mutex> lock(g_input_mutex);
        output << g_input_queue.size();
    }
    std::string error = get_error();
    output << ",\"error\":\"";
    for (char c : error) {
        if (c == '"' || c == '\\') output << '\\';
        if (c == '\n' || c == '\r') output << ' ';
        else output << c;
    }
    output << "\"}";
    return output.str();
}

}