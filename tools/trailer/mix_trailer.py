#!/usr/bin/env python3
"""The trailer's sound: the music edit (Cohort: its opening 0.40 - 18.546 s, then from the crash at 1:22.52 to the end),
the Empyrean's voice with each line of the cold open, the codec opening / closing, the title's letter chimes under the music.
Times match src/sim/trailer.cpp. Writes mix.wav (48 kHz stereo, float)."""
import numpy as np, wave, subprocess, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SR = 48000
LENGTH = 117.90


def load_f32(path):
    return np.fromfile(path, dtype=np.float32).reshape(-1, 2)


def load_wav(path, speed=1.0):
    """mono 44.1k WAV -> 48k stereo float; speed < 1 plays it slower (lower)"""
    w = wave.open(path)
    x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768.0
    sr = w.getframerate() * speed
    n = int(len(x) * SR / sr)
    t = np.arange(n) * (sr / SR)
    y = np.interp(t, np.arange(len(x)), x).astype(np.float32)
    return np.stack([y, y], axis=1)


out = np.zeros((int(LENGTH * SR) + SR, 2), np.float32)


def put(sig, at, gain=1.0, pan=0.0):
    i = int(round(at * SR))
    sig = sig.copy()
    if pan:
        sig[:, 0] *= min(1.0, 1.0 - pan)
        sig[:, 1] *= min(1.0, 1.0 + pan)
    j = min(len(out), i + len(sig))
    out[i:j] += sig[: j - i] * gain


# ---- the music: two pieces of one track, joined on a downbeat with a short crossfade
music = load_f32(os.path.join(HERE, 'cohort48.f32'))
Tm = 11.42           # trailer time of track 0.40
a0, a1 = 0.40, 18.546 - 0.004
b0 = 82.520 - 0.004
xf = int(0.008 * SR)
A = music[int(a0 * SR): int(a1 * SR) + xf].copy()
B = music[int(b0 * SR) - 0:].copy()
fade = np.linspace(0, 1, xf, dtype=np.float32)[:, None]
A[-xf:] *= (1 - fade)
B[:xf] *= fade
A[: int(0.004 * SR)] *= np.linspace(0, 1, int(0.004 * SR), dtype=np.float32)[:, None]
put(A, Tm)
put(B, Tm + (a1 - a0))  # B's first sample lands where A's crossfade begins
print('join at trailer %.3f s; crash (82.520) at %.3f s; end at %.2f s' % (Tm + a1 - a0, Tm + a1 - a0 + 0.004, Tm + a1 - a0 + len(B) / SR))

# ---- the cold open
sfx = os.path.join(HERE, 'sfx')
voice = load_wav(os.path.join(sfx, 'sfx_voice_empyrean.wav'))
voice2 = load_wav(os.path.join(sfx, 'sfx_voice_empyrean.wav'), speed=0.95)  # (a touch lower: the question)
v2 = voice2.copy()
# fade the second line's tail as the channel closes (10.45 - 10.75)
f0, f1 = int((10.45 - 6.95) * SR), int((10.75 - 6.95) * SR)
if f0 < len(v2):
    n = min(len(v2), f1) - f0
    v2[f0:f0 + n] *= np.linspace(1, 0, n, dtype=np.float32)[:, None]
    v2[f0 + n:] = 0
VG = 10 ** (5 / 20)  # +5 dB: the voice up front with no music under it
put(voice, 1.95, VG)
put(v2, 6.95, VG)
put(load_wav(os.path.join(sfx, 'sfx_codec_open.wav')), 1.20, 0.75)
put(load_wav(os.path.join(sfx, 'sfx_codec_close.wav')), 10.70, 0.75)

# ---- the title's letters: a chime each, left to right, soft under the music
glyph = load_wav(os.path.join(sfx, 'sfx_title_glyph.wav'))
name = 'FALLEN IMPERIUM'
for i, ch in enumerate(name):
    if ch == ' ':
        continue
    put(glyph, 11.40 + 0.700 + 0.210 * i, 0.32, -0.7 + 1.4 * i / (len(name) - 1))

out = out[: int(LENGTH * SR)]
# a gentle fade over the last 1.2 s (the track has rung out by then)
n = int(1.2 * SR)
out[-n:] *= np.linspace(1, 0, n, dtype=np.float32)[:, None]
peak = np.abs(out).max()
print('peak before limiting: %.2f dBFS' % (20 * np.log10(peak)))
if peak > 0.98:  # a soft limiter on the few peaks the voice / chimes add
    k = 0.98
    over = np.abs(out) > k
    out[over] = np.sign(out[over]) * (k + (1 - k) * np.tanh((np.abs(out[over]) - k) / (1 - k)))
pcm = (np.clip(out, -1, 1) * 32767).astype(np.int16)
w = wave.open(os.path.join(HERE, 'mix.wav'), 'wb')
w.setnchannels(2)
w.setsampwidth(2)
w.setframerate(SR)
w.writeframes(pcm.tobytes())
w.close()
print('mix.wav: %.2f s' % (len(pcm) / SR))
