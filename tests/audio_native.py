import ctypes
import io
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import wave

root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp'
audio = src / 'extern/audio'

def run(*args):
    subprocess.run(args, check=True, stdout=subprocess.DEVNULL)

def make_wav(channels, frames):
    output = io.BytesIO()
    with wave.open(output, 'wb') as stream:
        stream.setnchannels(channels)
        stream.setsampwidth(2)
        stream.setframerate(48000)
        stream.writeframes(struct.pack('<' + 'h' * channels, *([1200, -2400] * channels)[:channels]) * frames)
    return output.getvalue()

with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp)
    vorbis = temp / 'vorbis.o'
    module = temp / 'audio.so'
    run(os.getenv('CC', 'gcc'), '-fPIC', '-c', str(audio / 'stb_vorbis.c'), '-o', str(vorbis))
    run(os.getenv('CXX', 'g++'), '-std=c++20', '-shared', '-fPIC', '-I' + str(audio),
        str(src / 'explorer/lua_audio.cpp'), str(vorbis), '-o', str(module))
    dll = ctypes.CDLL(str(module))
    decode = dll.bnm_audio_decode
    pointer = ctypes.POINTER
    decode.argtypes = [ctypes.c_char_p, ctypes.c_size_t, pointer(ctypes.c_void_p), pointer(ctypes.c_long),
                       pointer(ctypes.c_int), pointer(ctypes.c_int), pointer(ctypes.c_char), ctypes.c_size_t]
    decode.restype = ctypes.c_int
    dll.bnm_audio_free_pcm.argtypes = [ctypes.c_void_p]
    dll.bnm_audio_free_pcm.restype = None

    def check(data, expected_channels=None, expected_frames=None):
        out = ctypes.c_void_p()
        frames = ctypes.c_long(-1)
        channels = ctypes.c_int(-1)
        rate = ctypes.c_int(-1)
        error = ctypes.create_string_buffer(256)
        success = decode(data, len(data), ctypes.byref(out), ctypes.byref(frames),
                         ctypes.byref(channels), ctypes.byref(rate), error, len(error))
        if expected_channels is None:
            assert not success and not out.value and not frames.value and not channels.value and not rate.value and error.value
            return
        assert success and out.value and frames.value > 0 and rate.value == 48000, error.value
        assert channels.value == expected_channels
        try:
            if expected_frames is not None:
                assert frames.value == expected_frames
                pcm = (ctypes.c_float * (frames.value * channels.value)).from_address(out.value)
                assert abs(pcm[0] - 1200 / 32768) < 1e-6
                if channels.value > 1:
                    assert abs(pcm[1] + 2400 / 32768) < 1e-6
        finally:
            dll.bnm_audio_free_pcm(out)

    check(b'')
    check(b'not audio' * 8)
    check(b'OggS' + b'\x00' * 24)
    check(make_wav(1, 0))
    check(make_wav(1, 800), 1, 800)
    data = make_wav(2, 9600)
    check(data, 2, 9600)
    if shutil.which('ffmpeg'):
        wav = temp / 'fixture.wav'
        wav.write_bytes(data)
        for extension in ['mp3', 'ogg']:
            target = temp / ('fixture.' + extension)
            run('ffmpeg', '-v', 'error', '-nostdin', '-i', str(wav), str(target))
            check(target.read_bytes(), 2)
    else:
        print('skip MP3 and Ogg generation: ffmpeg unavailable')

print('native decoder fixtures passed')
