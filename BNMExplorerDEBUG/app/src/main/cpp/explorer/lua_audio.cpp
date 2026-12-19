/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./lua_audio.cpp
             Decode and play audio clips
*/

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <climits>
#include <string>

#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"

extern "C" {
typedef struct stb_vorbis stb_vorbis;
typedef int64_t stb_vorbis_int64;
typedef struct {
    char* alloc_buffer;
    int alloc_buffer_length_in_bytes;
} stb_vorbis_alloc;
typedef struct {
    unsigned int sample_rate;
    int channels;
    unsigned int setup_memory_required;
    unsigned int setup_temp_memory_required;
    unsigned int temp_memory_required;
    int max_frame_size;
} stb_vorbis_info;
stb_vorbis* stb_vorbis_open_memory(const unsigned char* data, int len, int* error, const stb_vorbis_alloc* alloc_buffer);
stb_vorbis_info stb_vorbis_get_info(stb_vorbis* decoder);
stb_vorbis_int64 stb_vorbis_stream_length_in_samples64(stb_vorbis* decoder);
int stb_vorbis_get_samples_float_interleaved(stb_vorbis* decoder, int channels, float* buffer, int num_floats);
void stb_vorbis_close(stb_vorbis* decoder);
}

extern "C" void bnm_audio_free_pcm(void* ptr) {
    free(ptr);
}

static const unsigned long long bnm_audio_max_samples = 32000000ULL;

static bool bnm_audio_sample_count(uint64_t frames, uint64_t channels, size_t& sample_count) {
    if (!frames || !channels || frames > bnm_audio_max_samples / channels) return false;
    sample_count = (size_t)(frames * channels);
    return true;
}

extern "C" int bnm_audio_decode(const uint8_t* data, size_t size, float** out_pcm, long* out_frames, int* out_channels, int* out_rate, char* err, size_t err_size) {
    *out_pcm = nullptr;
    *out_frames = 0;
    *out_channels = 0;
    *out_rate = 0;
    if (!data || size < 16) {
        snprintf(err, err_size, "data is too small to be audio");
        return 0;
    }
    bool is_wav = size >= 12 && !memcmp(data, "RIFF", 4) && !memcmp(data + 8, "WAVE", 4);
    bool is_ogg = size >= 4 && !memcmp(data, "OggS", 4);
    bool is_mp3 = (size >= 2 && data[0] == 0xFF && (data[1] & 0xE0) == 0xE0) || (size >= 3 && !memcmp(data, "ID3", 3));
    (void)is_mp3;
    if (is_wav) {
        drwav wav;
        if (!drwav_init_memory(&wav, data, size, nullptr)) {
            snprintf(err, err_size, "wav decode failed");
            return 0;
        }
        drwav_uint64 frames = wav.totalPCMFrameCount;
        unsigned int channels = wav.channels;
        unsigned int rate = wav.sampleRate;
        if (!frames || !channels || !rate) {
            drwav_uninit(&wav);
            snprintf(err, err_size, "wav file contains no audio");
            return 0;
        }
        size_t sample_count = 0;
        if (channels > INT_MAX || rate > INT_MAX) {
            drwav_uninit(&wav);
            snprintf(err, err_size, "wav metadata is invalid");
            return 0;
        }
        if (!bnm_audio_sample_count(frames, channels, sample_count)) {
            drwav_uninit(&wav);
            snprintf(err, err_size, "audio is too long (over 32M samples)");
            return 0;
        }
        float* pcm = (float*)malloc(sizeof(float) * sample_count);
        if (!pcm) {
            drwav_uninit(&wav);
            snprintf(err, err_size, "out of memory");
            return 0;
        }
        drwav_uint64 decoded_frames = drwav_read_pcm_frames_f32(&wav, frames, pcm);
        drwav_uninit(&wav);
        if (decoded_frames != frames) {
            free(pcm);
            snprintf(err, err_size, "wav decode failed");
            return 0;
        }
        *out_pcm = pcm;
        *out_frames = (long)frames;
        *out_channels = (int)channels;
        *out_rate = (int)rate;
        return 1;
    }
    if (is_ogg) {
        if (size > INT_MAX) {
            snprintf(err, err_size, "audio file is too large to decode");
            return 0;
        }
        int decode_error = 0;
        stb_vorbis* decoder = stb_vorbis_open_memory(data, (int)size, &decode_error, nullptr);
        if (!decoder) {
            snprintf(err, err_size, "ogg decode failed (%d)", decode_error);
            return 0;
        }
        stb_vorbis_info info = stb_vorbis_get_info(decoder);
        stb_vorbis_int64 frames = stb_vorbis_stream_length_in_samples64(decoder);
        size_t sample_count = 0;
        if (frames <= 0 || info.channels <= 0 || info.sample_rate == 0 || info.sample_rate > INT_MAX) {
            stb_vorbis_close(decoder);
            snprintf(err, err_size, "ogg metadata is invalid");
            return 0;
        }
        if (!bnm_audio_sample_count((uint64_t)frames, (uint64_t)info.channels, sample_count)) {
            stb_vorbis_close(decoder);
            snprintf(err, err_size, "audio is too long (over 32M samples)");
            return 0;
        }
        float* pcm = (float*)malloc(sizeof(float) * sample_count);
        if (!pcm) {
            stb_vorbis_close(decoder);
            snprintf(err, err_size, "out of memory");
            return 0;
        }
        stb_vorbis_int64 decoded_frames = 0;
        while (decoded_frames < frames) {
            size_t decoded_samples = (size_t)decoded_frames * (size_t)info.channels;
            int remaining_samples = (int)(sample_count - decoded_samples);
            int got = stb_vorbis_get_samples_float_interleaved(decoder, info.channels, pcm + decoded_samples, remaining_samples);
            if (got <= 0) break;
            decoded_frames += got;
        }
        stb_vorbis_close(decoder);
        if (decoded_frames <= 0) {
            free(pcm);
            snprintf(err, err_size, "ogg decode failed");
            return 0;
        }
        *out_pcm = pcm;
        *out_frames = (long)decoded_frames;
        *out_channels = info.channels;
        *out_rate = (int)info.sample_rate;
        return 1;
    }
    drmp3 mp3;
    if (!drmp3_init_memory(&mp3, data, (size_t)size, nullptr)) {
        snprintf(err, err_size, "unknown audio format (not wav, ogg or mp3)");
        return 0;
    }
    drmp3_uint64 frames = drmp3_get_pcm_frame_count(&mp3);
    if (mp3.channels == 0 || mp3.sampleRate == 0 || mp3.sampleRate > INT_MAX) {
        drmp3_uninit(&mp3);
        snprintf(err, err_size, "mp3 metadata is invalid");
        return 0;
    }
    int channels = (int)mp3.channels;
    int rate = (int)mp3.sampleRate;
    size_t sample_count = 0;
    if (!frames || channels <= 0 || rate <= 0) {
        drmp3_uninit(&mp3);
        snprintf(err, err_size, "mp3 contains no audio");
        return 0;
    }
    if (!bnm_audio_sample_count(frames, (uint64_t)channels, sample_count)) {
        drmp3_uninit(&mp3);
        snprintf(err, err_size, "audio is too long (over 32M samples)");
        return 0;
    }
    float* pcm = (float*)malloc(sizeof(float) * sample_count);
    if (!pcm) {
        drmp3_uninit(&mp3);
        snprintf(err, err_size, "out of memory");
        return 0;
    }
    drmp3_uint64 got = drmp3_read_pcm_frames_f32(&mp3, frames, pcm);
    drmp3_uninit(&mp3);
    if (!got) {
        free(pcm);
        snprintf(err, err_size, "mp3 decode failed");
        return 0;
    }
    *out_pcm = pcm;
    *out_frames = (long)got;
    *out_channels = channels;
    *out_rate = rate;
    return 1;
}
