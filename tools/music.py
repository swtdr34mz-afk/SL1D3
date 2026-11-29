#!/usr/bin/env python3
"""The sound of the demo film: a techno track whose synths follow SL1D3's fader.

  music.py FILMDIR      reads FILMDIR/meters.csv (the fader every frame), writes FILMDIR/audio.wav and adds a KICK column

What the fader moves is what the demo transition moves (BREAK at 0, DROP at 1):
  Peak cutoff (smooth), resonance, reverb send (early, first half), Hydrasynth filter (late), Digitakt kick level
  (last quarter), hat decay (jumps at 90 %), delay feedback (second half). 128 BPM, A minor, 32 bars.
"""
import csv, os, sys
import numpy as np
from scipy.signal import lfilter, fftconvolve

FILM = sys.argv[1]
SR, BPM, FPS = 48000, 128.0, 30.0
BEAT = 60.0 / BPM
rows = list(csv.DictReader(open(os.path.join(FILM, "meters.csv"))))
NF = len(rows)
N = int(NF / FPS * SR)
t = np.arange(N) / SR
beat = t / BEAT
fpos = np.array([float(r["pos"]) for r in rows])
fgl = np.array([float(r["gliding"]) for r in rows])
fprog = np.array([float(r["progress"]) for r in rows])
x = np.interp(t * FPS, np.arange(NF), fpos)
glide = np.interp(t * FPS, np.arange(NF), fgl)
prog = np.interp(t * FPS, np.arange(NF), fprog)
rng = np.random.default_rng(3)

def win(x, a, b): return np.clip((x - a) / (b - a), 0, 1)
def smooth(u): return u * u * (3 - 2 * u)
def early(u): return 1 - (1 - u) ** 3
def late(u): return u ** 3

# what the synths do (0..1, as the parameter rows map them)
cut_peak = smooth(x)                       # Peak cutoff, whole fader
res_peak = 1 - win(x, 0, 0.6)              # resonance falls
rev_send = 1 - early(win(x, 0, 0.5))       # reverb send closes in the first half
hydra = late(x)                            # Hydrasynth filter opens late
kick_lvl = win(x, 0.75, 1.0)               # the kick only in the last quarter
hat_open = (x >= 0.9).astype(float)        # hat decay jumps
dly_fb = win(x, 0.5, 1.0)                  # delay feedback in the second half

def lowpass(sig, cutoff_hz, q=0.8, block=64):
    """a resonant low-pass whose cutoff changes over time (block by block)"""
    out = np.zeros_like(sig)
    zi = np.zeros(2)
    for i in range(0, len(sig), block):
        fc = float(np.clip(cutoff_hz[i], 30, SR * 0.45))
        w = 2 * np.pi * fc / SR
        qq = float(q[i]) if np.ndim(q) else q
        alpha = np.sin(w) / (2 * qq)
        cw = np.cos(w)
        b = np.array([(1 - cw) / 2, 1 - cw, (1 - cw) / 2])
        a = np.array([1 + alpha, -2 * cw, 1 - alpha])
        b /= a[0]; a /= a[0]
        out[i:i + block], zi = lfilter(b, a, sig[i:i + block], zi=zi)
    return out

def saw(freq_arr):
    ph = np.cumsum(freq_arr / SR) % 1.0
    return 2 * ph - 1

def env(n, attack, decay):
    k = np.arange(n) / SR
    e = np.minimum(1, k / max(attack, 1e-4)) * np.exp(-k / decay)
    return e

def place(buf, start, sig, gain=1.0):
    s = int(start)
    if s >= len(buf): return
    e = min(len(buf), s + len(sig))
    buf[s:e] += sig[:e - s] * gain

def at(b): return b * BEAT * SR

# the chords: Am, F, C, G (a bar each)
ROOTS = [55.0, 43.65, 65.41, 49.0]
CHORDS = [[220.0, 261.63, 329.63], [174.61, 220.0, 261.63], [261.63, 329.63, 392.0], [196.0, 246.94, 293.66]]
def bar_of(b): return int(b // 4) % 4

# ---- drums
kick = np.zeros(N)
kick_env = np.zeros(N)
kn = int(0.45 * SR)
kt = np.arange(kn) / SR
kf = 48 + 110 * np.exp(-kt / 0.035)
ksig = np.sin(2 * np.pi * np.cumsum(kf) / SR) * np.exp(-kt / 0.22)
ksig += 0.25 * np.tanh(4 * ksig)
click = rng.normal(0, 1, 300) * np.exp(-np.arange(300) / 40) * 0.25
ksig[:300] += click
for b in range(128):
    g = float(kick_lvl[int(min(at(b), N - 1))])
    if g > 0.01:
        place(kick, at(b), ksig, g)
        place(kick_env, at(b), np.exp(-kt / 0.18), g)

hats = np.zeros(N)
for s in range(128 * 4):
    b = s / 4
    i = int(min(at(b), N - 1))
    accent = 1.0 if s % 2 == 1 else 0.45
    dec = 0.02 + 0.07 * hat_open[i] * (1.0 if s % 4 == 2 else 0.4)
    n = int(SR * (dec * 5))
    h = rng.normal(0, 1, n) * env(n, 0.0005, dec)
    h = lfilter([1, -1], [1, -0.6], h)
    h = lfilter([0.55], [1, -0.45], h)          # take the fizz off
    place(hats, at(b), h, 0.14 * accent * (0.55 + 0.45 * x[i]))

clap = np.zeros(N)
for b in range(1, 128, 2):
    i = int(min(at(b), N - 1))
    g = win(x[i], 0.45, 1.0)
    if g < 0.02: continue
    n = int(0.25 * SR)
    c = rng.normal(0, 1, n) * (env(n, 0.001, 0.07) + 0.6 * np.concatenate([env(n // 3, 0.0005, 0.008)] * 3 + [np.zeros(n - 3 * (n // 3))]))
    c = lfilter([1, -0.95], [1], c)
    place(clap, at(b), c, 0.22 * g)

# ---- bass: rolling 16ths (2, 3, 4 of every beat), Peak's filter
bass = np.zeros(N)
freq = np.zeros(N)
gate = np.zeros(N)
for s in range(128 * 4):
    if s % 4 == 0: continue
    b = s / 4
    i0, i1 = int(at(b)), int(at(b + 0.2))
    freq[i0:i1] = ROOTS[bar_of(b)] * (2 if s % 4 == 3 and s % 16 > 8 else 1)
    gate[i0:i1] = 1
freq = np.where(freq > 0, freq, 55.0)
genv = lfilter([0.01], [1, -0.99], gate)
bass = (saw(freq) * 0.7 + saw(freq * 1.005) * 0.5) * genv
bass = lowpass(bass, 180 * 2 ** (cut_peak * 4.6) + 2500 * genv * cut_peak, q=0.7 + 4.0 * res_peak)
bass *= 0.32

# ---- pad: detuned saws, wide open in the break, in the reverb
pad = np.zeros(N)
for k in range(32):
    ch = CHORDS[k % 4]
    i0, i1 = int(at(k * 4)), int(at(k * 4 + 4))
    seg = np.zeros(i1 - i0)
    tt = np.arange(i1 - i0) / SR
    for f in ch:
        for d in (0.997, 1.0, 1.004):
            seg += np.sin(2 * np.pi * f * d * tt + rng.uniform(0, 6)) * 0.5 + (2 * ((f * d * tt + rng.uniform()) % 1) - 1) * 0.25
    fade = np.minimum(1, np.minimum(tt / 0.03, (tt[-1] - tt) / 0.03))
    pad[i0:i1] += seg * fade
pad = lowpass(pad, 900 + 1800 * (1 - x) + 400 * np.sin(beat * 0.4), q=0.7)
pad *= 0.06 * (1.0 - 0.45 * x)

# ---- arp: Hydrasynth, 16ths up the chord, its filter opens late, into the delay
arp = np.zeros(N)
afreq = np.full(N, 440.0)
agate = np.zeros(N)
for s in range(128 * 4):
    b = s / 4
    ch = CHORDS[bar_of(b)]
    notes = [ch[0] * 2, ch[1] * 2, ch[2] * 2, ch[1] * 4]
    i0, i1 = int(at(b)), int(at(b + 0.18))
    afreq[i0:int(at(b + 0.25))] = notes[s % 4]
    agate[i0:i1] = 1
aenv = lfilter([0.02], [1, -0.98], agate)
arp = (saw(afreq) + 0.5 * saw(afreq * 1.01)) * aenv
arp = lowpass(arp, 350 * 2 ** (hydra * 4.3) + 1200 * aenv * hydra, q=2.5)
arp *= 0.10

# delay on the arp: dotted eighth, feedback from the fader
D = int(0.75 * BEAT * SR)
dly_in = arp * (0.35 + 0.65 * dly_fb)
dly = np.zeros(N)
for k in range(0, N, D):
    e = min(N, k + D)
    prev = dly[k - D:e - D] if k >= D else np.zeros(e - k)
    dly[k:e] = dly_in[k:e] + prev * (0.25 + 0.4 * dly_fb[k:e])
dly = lfilter([0.3, 0.3], [1, -0.2], dly) - dly_in * 0.6

# ---- the riser while a glide runs, and a snare roll into the drop
riser = rng.normal(0, 1, N) * glide * prog ** 1.6
riser = lowpass(riser, 300 + 9000 * prog ** 2, q=3.0) * 0.25
roll = np.zeros(N)
for start in (44.0,):   # into the drop (the glide back down gets none)
    for s in range(16):
        b = start + s / 4
        n = int(0.12 * SR)
        sn = rng.normal(0, 1, n) * env(n, 0.001, 0.04) + np.sin(2 * np.pi * 190 * np.arange(n) / SR) * env(n, 0.001, 0.05)
        place(roll, at(b), sn, 0.05 + 0.2 * (s / 15) ** 2)

# ---- impacts: the title, the drop, the cut
boom = np.zeros(N)
for b in (8.0, 48.0, 112.0):
    n = int(2.0 * SR)
    tt = np.arange(n) / SR
    bm = np.sin(2 * np.pi * np.cumsum(40 + 60 * np.exp(-tt / 0.08)) / SR) * np.exp(-tt / 0.7)
    crash = lowpass(rng.normal(0, 1, n), np.full(n, 7000.0)) * np.exp(-tt / 0.9) * 0.25
    place(boom, at(b), bm * 0.5 + crash)

# ---- reverb: a long dark hall for the pad (its send from the fader) and a little of everything else
irn = int(3.2 * SR)
ir = rng.normal(0, 1, irn) * np.exp(-np.arange(irn) / SR / 0.9)
ir = lowpass(ir, np.full(irn, 4500.0))
ir /= np.sqrt(np.sum(ir ** 2))
send = pad * (0.4 + 2.6 * rev_send) + arp * 0.8 * rev_send + clap * 0.3 + roll * 0.4
wet = fftconvolve(send, ir)[:N] * 0.7

# ---- the mix: the kick pumps the bass and the pad
duck = 1 - 0.55 * np.clip(kick_env, 0, 1)
mix = kick * 0.8 + (bass + pad + wet * 0.8) * duck + hats + clap + arp + dly * 0.5 + riser + roll + boom * 0.8
# the very end: let it ring out over the last two beats
fade = 1 - smooth(win(beat, 126.0, 128.0))
mix *= fade
mix = np.tanh(mix * 1.1) / 1.1

stereo = np.stack([mix + 0.15 * (dly * 0.5 + wet * 0.3), mix - 0.15 * (dly * 0.5 - wet * 0.3)], axis=1)
stereo /= np.max(np.abs(stereo)) * 1.05

import wave
with wave.open(os.path.join(FILM, "audio.wav"), "wb") as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
    w.writeframes((stereo * 32767).astype("<i2").tobytes())

# the kick for the editor (the frame is kicked on every kick)
spf = SR / FPS
kv = [float(np.max(kick_env[int(f * spf):int((f + 1) * spf)])) if int(f * spf) < N else 0.0 for f in range(NF)]
with open(os.path.join(FILM, "meters.csv"), "w", newline="") as f:
    out = csv.writer(f)
    keys = [k for k in rows[0].keys() if k != "KICK"]
    out.writerow(keys + ["KICK"])
    for r, k in zip(rows, kv):
        out.writerow([r[q] for q in keys] + ["%.4f" % k])
print("audio done", N / SR, "s")
