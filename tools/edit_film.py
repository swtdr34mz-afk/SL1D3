#!/usr/bin/env python3
"""The YouTube demo of SL1D3, cut from what the app filmed of itself (SL1D3_DEMO=film, every frame at 3x) and
the sound tools/music.py made from the fader's moves.

  edit_film.py FILMDIR OUT.mp4 [section ...]
  edit_film.py FILMDIR --stills frame ...

One minute, 32 bars at 128 BPM, 1920x1080 at 30 fps. Same cut as the DRUMFRUIT INSECT film: no zooming, fixed
framings of the real screen (the fader framing travels with the fader cap), hard cuts on the beat with a short
RGB/slice glitch, split screens, the frame kicked by every kick drum, white flashes on the drops, big type wiped in
and glitched out, a thin HUD. The story: one fader, the problem, capture the break, capture the drop, press B,
the drop, throw, curves, your controller, the MIDI cable, songs, back to the break, "why didn't this exist before",
cut, end card. Rendered in sections of two bars, joined without encoding again.
"""
import csv, math, os, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H, FPS, BPM = 1920, 1080, 30, 128.0
FPB = FPS * 60.0 / BPM            # frames a beat (14.0625)
SRC = 3.0                         # the screen's pixels a unit in the filmed frames
PW, PH = 1320, 840                # the window, in units
BLUE = (111, 178, 255)            # scene A
PINK = (255, 122, 166)            # scene B
VIOLET = (199, 155, 255)
CYAN = VIOLET                     # the default accent (the helpers call it CYAN)
FONT_BIG = "/usr/share/fonts/truetype/google-fonts/ofl/anton/Anton-Regular.ttf"
FONT_SUB = "/usr/share/fonts/opentype/inter/InterDisplay-SemiBold.otf"
FONT_MONO = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"

FILM = sys.argv[1]
OUT = sys.argv[2]
STILLS = OUT == "--stills"
ONLY = set(int(s) for s in sys.argv[3:]) if not STILLS else set()
STILL_FRAMES = [int(s) for s in sys.argv[3:]] if STILLS else []

# ------------------------------------------------------------------------------------------------ framings
R = {   # (x, y, w, h) in units of the 1320 x 840 window, 16:9
    "deck": (264, 60, 1042, 586),
    "pads": (268, 150, 640, 360),
    "glide": (700, 190, 620, 349),
    "clock": (760, 0, 560, 315),
    "notice": (330, 0, 660, 371),
    "rows_l": (264, 400, 760, 428),
    "rows_r": (546, 400, 760, 428),
    "rows": (264, 254, 1042, 586),
    "live": (630, 440, 560, 315),
    "curve": (780, 430, 540, 304),
    "footer": (264, 435, 720, 405),
    "sidebar": (0, 64, 560, 315),
    "devices": (0, 525, 560, 315),
}
FOLLOW = "follow"                 # the fader, travelling with its cap

def C(r, **k): return dict(kind="crop", rect=r, **k)
def S(*rs, **k): return dict(kind="split", rects=rs, **k)
def F(**k): return dict(kind="full", **k)
def pane(cx, cy, w=300, h=405): return (cx - w / 2, cy - h / 2, w, h)
P_CAP = "cap"                     # a pane on the fader cap (follows it)
P_LIVE = pane(917, 610)           # the NOW column
P_ROWS = pane(700, 610, 420)      # names and A values
P_CURVE = pane(1150, 610, 300)
P_PADS = pane(495, 330, 420, 300)
P_SIDE = pane(125, 260, 250, 400)

SHOTS = []
def add(b0, b1, shot): SHOTS.append((b0, b1, shot))

# bars 0-1: cold open - the fader slammed between break and drop, a strobe of framings on the beats
for i, r in enumerate([FOLLOW, R["live"], FOLLOW, R["rows_r"]]):
    add(i, i + 1, dict(kind="strobe", rect=r))
add(4, 6, C(R["deck"], glitch=3))
add(6, 7, C(FOLLOW))
add(7, 8, S(P_CAP, P_LIVE, P_ROWS))
# bar 2: the title
add(8, 12, dict(kind="title"))
# bar 3: the problem
add(12, 14, C(R["rows_l"]))
add(14, 15, C(R["rows_r"]))
add(15, 16, C(R["live"], glitch=3))
# bars 4-5: capture the break
add(16, 17, C(R["rows"]))
add(17, 20, C(R["footer"]))
add(20, 21, C(R["devices"]))
add(21, 23, C(R["footer"]))
add(23, 24, C(R["rows"], flash=0.6, glitch=3))
# bars 6-7: capture the drop
add(24, 27, C(R["footer"]))
add(27, 29, C(R["rows_r"]))
add(29, 31, C(R["footer"]))
add(31, 32, C(R["rows_r"], flash=0.6, glitch=3))
# bars 8-11: press B, the glide (4 bars)
add(32, 34, C(R["pads"], spot=638, spotw=70))
add(34, 36, C(FOLLOW))
add(36, 38, C(R["glide"]))
add(38, 39, C(R["clock"]))
add(39, 40, C(FOLLOW))
add(40, 42, S(P_CAP, P_LIVE, P_CURVE))
add(42, 44, C(FOLLOW))
add(44, 45, C(R["rows_r"]))
add(45, 46, C(FOLLOW))
add(46, 47, C(R["live"]))
for j in range(4):
    add(47 + j * 0.25, 47.25 + j * 0.25, C([FOLLOW, R["rows_l"], FOLLOW, R["live"]][j], glitch=2, flash=0.3 * j / 3))
# bars 12-15: the drop
drop = [F(flash=1.0, shake=2.5), C(FOLLOW), C(R["rows_r"]), C(R["live"]), C(R["deck"]), C(R["deck"]), S(P_CAP, P_LIVE, P_ROWS),
        C(FOLLOW), C(R["rows"]), C(R["rows"]), C(R["devices"]), C(R["live"]), C(R["deck"]), C(R["deck"]), C(FOLLOW), C(R["rows_r"])]
for j, sh in enumerate(drop):
    sh.setdefault("glitch", 2)
    add(48 + j, 49 + j, sh)
# bars 16-17: throw
add(64, 66, C(R["pads"], spot=495, spotw=70))
add(66, 67, C(FOLLOW, glitch=3))
add(67, 68, C(R["rows_r"]))
add(68, 70, C(R["deck"]))
add(70, 71, C(R["pads"], spot=495, spotw=70, glitch=3))
add(71, 72, C(FOLLOW, glitch=3))
# bars 18-19: curves and windows, the fader by hand
add(72, 74, C(R["curve"], spot=1100, spotw=44))
add(74, 76, C(FOLLOW))
add(76, 78, C(R["curve"], spot=1208, spotw=60))
add(78, 80, S(P_CAP, P_CURVE, P_LIVE))
# bars 20-21: your controller
add(80, 82, C(R["deck"]))
add(82, 84, C(R["notice"]))
add(84, 88, C(FOLLOW))
# bars 22-23: the MIDI cable, songs
add(88, 90, C(R["rows_l"], spot=282, spotw=18))
add(90, 92, C(R["devices"]))
add(92, 96, C(R["sidebar"]))
# bars 24-27: back to the break, the question
add(96, 98, C(R["pads"], spot=352, spotw=70))
add(98, 100, C(FOLLOW))
add(100, 102, C(R["deck"]))
add(102, 104, S(P_CAP, P_LIVE, P_ROWS))
add(104, 108, C(FOLLOW, dim=0.45))
add(108, 111, C(R["rows"], dim=0.45))
for j in range(4):
    add(111 + j * 0.25, 111.25 + j * 0.25, C([FOLLOW, R["glide"], FOLLOW, R["pads"]][j], glitch=2, flash=0.35 * j / 3))
# bars 28-29: or just cut
fin = [F(flash=1.0, shake=2.5), C(FOLLOW), C(R["rows_r"]), C(R["live"]), S(P_CAP, P_LIVE, P_ROWS), C(R["deck"]), C(R["pads"]), C(R["rows"])]
for j, sh in enumerate(fin):
    sh.setdefault("glitch", 2)
    add(112 + j, 113 + j, sh)
# bars 30-31: the end card
add(120, 128, dict(kind="end"))
SHOTS.sort(key=lambda s: s[0])

# the words: (start beat, end beat, headline, line under it, tag top left, colour)
TEXTS = [
    (0, 4, "ONE FADER.", None, "SL1D3  //  SWTD AUDIO", VIOLET),
    (4, 8, "YOUR WHOLE RIG.", "break to drop on every synth at once", None, PINK),
    (12, 16, "THE DROP IS COMING.", "5 synths · 2 hands · filter, reverb, level, decay", "THE PROBLEM", BLUE),
    (16, 24, "CAPTURE THE BREAK", "press capture · turn the knobs on your synths", "STEP 1", BLUE, "top"),
    (24, 32, "CAPTURE THE DROP", "same knobs · new positions · done", "STEP 2", PINK, "top"),
    (32, 36, "PRESS B", "everything glides over 4 bars", "STEP 3", PINK),
    (36, 40, "LOCKED TO YOUR CLOCK", "starts on the next bar · 1 beat to 16 bars", None, VIOLET),
    (40, 44, "EVERY SYNTH. AT ONCE.", "filters open · reverb dries up · kick comes in", None, PINK),
    (48, 52, "DROP.", None, "BAR 13", PINK),
    (52, 56, "NO HANDS ON 5 BOXES.", "one move · perfect timing", None, PINK),
    (64, 72, "THROW", "hold: back to the break · let go: drop", "FOR FILLS", VIOLET),
    (72, 76, "ITS OWN CURVE", "smooth · early · late · jump", "EVERY PARAMETER", VIOLET),
    (76, 80, "ITS OWN PART OF THE FADER", "reverb only in the last third", "EVERY PARAMETER", VIOLET),
    (80, 84, "YOUR CONTROLLER", "midi learn · any fader · any pad", None, VIOLET),
    (84, 88, "SOFT PICKUP", "the hardware fader takes over · nothing jumps", None, VIOLET),
    (88, 92, "NEVER CHOKES YOUR MIDI CABLE", "only what changes · at DIN speed", None, VIOLET),
    (92, 96, "ONE TRANSITION PER SONG", "program change · BR41NROD setlists", None, VIOLET),
    (96, 100, "PRESS A", "slide back into the break", None, BLUE),
    (104, 108, "WHY DIDN'T THIS", None, None, VIOLET, "big"),
    (108, 111.5, "EXIST BEFORE?", None, None, VIOLET, "big"),
    (112, 116, "OR JUST CUT.", "instant drop · on the bar", None, PINK),
]

# ------------------------------------------------------------------------------------------------ helpers
def font(path, size):
    return ImageFont.truetype(path, size)

meters = []
with open(os.path.join(FILM, "meters.csv")) as f:
    for row in csv.DictReader(f):
        if all(v not in (None, "") for v in row.values()):
            meters.append(row)
NF = len(meters)
kick = np.array([float(r["KICK"]) for r in meters])
onset = np.zeros(NF)
for i in range(1, NF):
    if kick[i] > 0.05 and kick[i] > kick[i - 1] * 1.25 + 0.01:
        onset[i] = min(1.0, kick[i] * 2.0)
# the kick's push, decaying over a few frames
push = np.zeros(NF)
for i in range(NF):
    for k in range(5):
        if i - k >= 0 and onset[i - k] > 0:
            push[i] = max(push[i], onset[i - k] * (1 - k / 5) ** 1.6)

_src_cache = {}
def source(f):
    f = min(max(f, 0), NF - 1)
    if f not in _src_cache:
        if len(_src_cache) > 4:
            _src_cache.clear()
        _src_cache[f] = Image.open(os.path.join(FILM, "f%05d.jpg" % f)).convert("RGB")
    return _src_cache[f]

def crop(src, rect, size):
    x, y, w, h = rect
    x = min(max(x, 0), PW - w)
    y = min(max(y, 0), PH - h)
    im = src.resize(size, Image.LANCZOS, box=(x * SRC, y * SRC, (x + w) * SRC, (y + h) * SRC))
    if size[0] / (w * SRC) > 1.05:
        im = im.filter(ImageFilter.UnsharpMask(radius=1.6, percent=70, threshold=2))
    return im

def full(src):
    """the whole panel, its height filling the frame, on a dark, blurred copy of itself"""
    small = src.resize((240, 176), Image.BILINEAR).filter(ImageFilter.GaussianBlur(6))
    bg = small.resize((W, int(W * 176 / 240)), Image.BILINEAR).crop((0, 0, W, H))
    bg = Image.fromarray((np.asarray(bg).astype(np.float32) * 0.22).astype(np.uint8))
    ph = H - 40
    pw = int(ph * PW / PH)
    pan = src.resize((pw, ph), Image.LANCZOS)
    bg.paste(pan, ((W - pw) // 2, 20))
    return bg

def split(src, rects, accent):
    n = len(rects)
    gap = 6
    pw = (W - gap * (n - 1)) // n
    out = Image.new("RGB", (W, H), (0, 0, 0))
    for i, r in enumerate(rects):
        x, y, w, h = r
        # the pane's own shape: keep its framing's height, fit its width
        want_w = h * pw / H
        r2 = (x + (w - want_w) / 2, y, want_w, h)
        out.paste(crop(src, r2, (pw, H)), (i * (pw + gap), 0))
    d = ImageDraw.Draw(out)
    for i in range(1, n):
        x = i * (pw + gap) - gap // 2 - 1
        d.rectangle((x - 1, 0, x + 1, H), fill=accent)
    return out

_vign = None
_grain = None
def finish(a, f):
    """vignette and a little film grain"""
    global _vign, _grain
    if _vign is None:
        yy, xx = np.mgrid[-1:1:H * 1j, -1:1:W * 1j]
        _vign = (1 - 0.30 * np.clip((xx ** 2 * 0.6 + yy ** 2) - 0.3, 0, 1))[..., None].astype(np.float32)
        rng = np.random.default_rng(7)
        _grain = [rng.normal(0, 4.0, (H // 2, W // 2)).astype(np.float32) for _ in range(6)]
    g = np.repeat(np.repeat(_grain[f % 6], 2, 0), 2, 1)[..., None]
    return a * _vign + g

def glitch(a, f, strength):
    """an RGB split and slices of the frame thrown sideways"""
    rng = np.random.default_rng(f * 31 + 5)
    s = int(14 * strength)
    out = a.copy()
    out[..., 0] = np.roll(a[..., 0], s, axis=1)
    out[..., 2] = np.roll(a[..., 2], -s, axis=1)
    for _ in range(int(3 + 5 * strength)):
        y0 = rng.integers(0, H - 20)
        hh = rng.integers(6, 60)
        out[y0:y0 + hh] = np.roll(out[y0:y0 + hh], int(rng.integers(-90, 90) * strength), axis=1)
    return out

def shake(a, amt, f):
    if amt <= 0.05:
        return a
    rng = np.random.default_rng(f)
    dx, dy = int(rng.integers(-1, 2) * amt * 4), int(amt * 5 + rng.integers(-1, 2) * amt * 2)
    return np.roll(np.roll(a, dy, axis=0), dx, axis=1)

_text_cache = {}
def text_layer(text, sub, accent, tag, top=False):
    key = (text, sub, accent, tag, top)
    if key in _text_cache:
        return _text_cache[key]
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    x0, y0 = (110, 130) if top else (110, 700)
    if text:
        size = 170 if len(text) < 12 else 130
        fb = font(FONT_BIG, size)
        tb = d.textbbox((0, 0), text, font=fb)
        # a dark band under it (legible on anything)
        band = Image.new("L", (W, H), 0)
        bd = ImageDraw.Draw(band)
        bd.rectangle((0, 0, W, y0 + 330) if top else (0, y0 - 40, W, H), fill=150)
        band = band.filter(ImageFilter.GaussianBlur(70))
        dark = Image.new("RGBA", (W, H), (0, 0, 0, 255))
        lay = Image.composite(dark, lay, band)
        d = ImageDraw.Draw(lay)
        d.rectangle((x0 - 40, y0 + 18, x0 - 28, y0 + (tb[3] - tb[1]) + 22), fill=accent + (255,))
        d.text((x0, y0 - tb[1] + 10), text, font=fb, fill=(255, 255, 255, 255))
        if sub:
            fs = font(FONT_SUB, 40)
            d.text((x0 + 4, y0 + (tb[3] - tb[1]) + 40), sub.upper(), font=fs, fill=accent + (255,))
    if tag:
        fm = font(FONT_MONO, 26)
        d.rectangle((60, 54, 72, 90), fill=accent + (255,))
        d.text((88, 56), tag, font=fm, fill=(235, 245, 250, 230))
    _text_cache[key] = lay
    return lay

def wipe(layer, t_in, t_out):
    """the text wiped in from the left (6 frames), glitched out (the last 3)"""
    a = np.asarray(layer).astype(np.float32)
    if t_in < 6:
        k = (t_in + 1) / 6.0
        k = 1 - (1 - k) ** 3
        cut = int(W * k)
        a = a.copy()
        a[:, cut:, 3] = 0
        a = np.roll(a, int((1 - k) * -60), axis=1)
    if t_out < 3:
        rng = np.random.default_rng(t_out + 99)
        a = a.copy()
        for _ in range(8):
            y0 = rng.integers(0, H - 30)
            a[y0:y0 + 30] = np.roll(a[y0:y0 + 30], int(rng.integers(-120, 120)), axis=1)
        a[..., 3] *= t_out / 3.0
    return a

def over(base, a):
    al = a[..., 3:4] / 255.0
    return base * (1 - al) + a[..., :3] * al

fpos = np.array([float(r["pos"]) for r in meters])

def follow_rect(f, w=640, h=360):
    """the fader framing: travels with the cap, a little behind it"""
    p = fpos[min(max(f, 0), NF - 1)]
    cx = 321 + p * 928
    return (min(max(cx - w / 2, 264), 1306 - w), 225 - h / 2, w, h)

def resolve(r, f):
    if r == FOLLOW:
        return follow_rect(f)
    if r == P_CAP:
        p = fpos[min(max(f, 0), NF - 1)]
        return pane(321 + p * 928, 250, 300, 405)
    return r

def big_text_layer(text, accent):
    key = ("big", text, accent)
    if key in _text_cache:
        return _text_cache[key]
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    fb = font(FONT_BIG, 230)
    tb = d.textbbox((0, 0), text, font=fb)
    x = (W - (tb[2] - tb[0])) // 2
    y = (H - (tb[3] - tb[1])) // 2 - tb[1]
    d.text((x + 6, y + 6), text, font=fb, fill=(0, 0, 0, 160))
    d.text((x, y), text, font=fb, fill=(255, 255, 255, 255))
    d.rectangle((x, y + tb[3] + 26, x + (tb[2] - tb[0]), y + tb[3] + 36), fill=accent + (255,))
    _text_cache[key] = lay
    return lay

def gradient_bar(d, x0, y0, x1, y1):
    for x in range(x0, x1):
        t = (x - x0) / max(1, x1 - x0 - 1)
        c = tuple(int(BLUE[i] + (PINK[i] - BLUE[i]) * t) for i in range(3))
        d.line((x, y0, x, y1), fill=c + (255,))

def title_card(src, f, t):
    bg = np.asarray(full(src)).astype(np.float32) * 0.3
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    fb = font(FONT_BIG, 380)
    tb = d.textbbox((0, 0), "SL1D3", font=fb)
    x = (W - (tb[2] - tb[0])) // 2
    d.text((x, 250 - tb[1]), "SL1D3", font=fb, fill=(255, 255, 255, 255))
    # the fader line under the name, its cap where the fader is
    y = 250 + (tb[3] - tb[1]) + 50
    gradient_bar(d, x, y, x + (tb[2] - tb[0]), y + 10)
    p = fpos[min(f, NF - 1)]
    cx = x + int(p * (tb[2] - tb[0]))
    d.rounded_rectangle((cx - 18, y - 34, cx + 18, y + 44), radius=6, fill=(60, 64, 70, 255), outline=(0, 0, 0, 255), width=3)
    d.rectangle((cx - 12, y + 3, cx + 12, y + 7), fill=(255, 255, 255, 255))
    fs = font(FONT_MONO, 32)
    sub = "ONE FADER. YOUR WHOLE RIG.  //  SWTD AUDIO"
    tb2 = d.textbbox((0, 0), sub, font=fs)
    d.text(((W - tb2[2]) // 2, 900), sub, font=fs, fill=VIOLET + (255,))
    a = np.asarray(lay).astype(np.float32)
    s = int(max(0, 6 - t) * 9 + push[f] * 10)
    out = over(bg, a)
    if s > 0:
        out[..., 0] = np.roll(out[..., 0], s, axis=1)
        out[..., 2] = np.roll(out[..., 2], -s, axis=1)
    return out

def end_card(src, f, t):
    bg = np.asarray(full(src)).astype(np.float32)
    k = min(1.0, t / 10.0)
    bg *= 1.0 - 0.75 * k
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    fb = font(FONT_BIG, 230)
    tb = d.textbbox((0, 0), "SL1D3", font=fb)
    x = (W - (tb[2] - tb[0])) // 2
    d.text((x, 170 - tb[1]), "SL1D3", font=fb, fill=(255, 255, 255, 255))
    gradient_bar(d, x, 170 + (tb[3] - tb[1]) + 34, x + (tb[2] - tb[0]), 170 + (tb[3] - tb[1]) + 42)
    fs = font(FONT_SUB, 50)
    lines = (("ONE FADER. YOUR WHOLE RIG.", (255, 255, 255)), ("FREE  ·  WINDOWS  ·  MAC  ·  LINUX", VIOLET))
    for i, (line, col_) in enumerate(lines):
        tb2 = d.textbbox((0, 0), line, font=fs)
        d.text(((W - tb2[2]) // 2, 560 + i * 76), line, font=fs, fill=col_ + (255,))
    fm = font(FONT_MONO, 32)
    for i, line in enumerate(("swtdr34mz-afk.github.io/SWTD.audio", "link in the description  ·  discord for bugs & ideas")):
        tb2 = d.textbbox((0, 0), line, font=fm)
        d.text(((W - tb2[2]) // 2, 780 + i * 52), line, font=fm, fill=(210, 220, 235, 255))
    a = np.asarray(lay).astype(np.float32)
    a[..., 3] *= min(1.0, t / 6.0)
    return over(bg, a)

def words(a, f):
    beat = f / FPB
    for tx in TEXTS:
        b0, b1, text, sub, tag, accent = tx[:6]
        if not (b0 <= beat < b1):
            continue
        f0, f1 = int(round(b0 * FPB)), int(round(b1 * FPB))
        if len(tx) > 6 and tx[6] == "big":
            layer = big_text_layer(text, accent)
        else:
            layer = text_layer(text, sub.upper() if sub else None, accent, tag, len(tx) > 6 and tx[6] == "top")
        a = over(a, wipe(layer, f - f0, f1 - 1 - f))
    return a

# ------------------------------------------------------------------------------------------------ a frame
def frame(f):
    beat = f / FPB
    shot, b0, b1 = None, 0, 0
    for s0, s1, sh in SHOTS:
        if s0 <= beat < s1:
            shot, b0, b1 = sh, s0, s1
    if shot is None:
        shot, b0, b1 = SHOTS[-1][2], SHOTS[-1][0], SHOTS[-1][1]
    f0, f1 = int(round(b0 * FPB)), int(round(b1 * FPB))
    t_in = f - f0
    src = source(f)
    kind = shot["kind"]
    accent = shot.get("accent", VIOLET)
    if kind == "title":
        return finish(title_card(src, f, t_in), f)
    if kind == "end":
        return finish(end_card(src, f, t_in), f)
    if kind == "strobe":
        a = np.asarray(crop(src, resolve(shot["rect"], f), (W, H))).astype(np.float32)
        k = 1.0 if t_in < 6 else max(0.25, 1.0 - (t_in - 6) / 4.0)
        a *= k
        if t_in < 2:
            a = a + (255 - a) * (0.55 if t_in == 0 else 0.2)
            a = glitch(a, f, 0.8)
        return finish(words(shake(a, push[f] * 1.5, f), f), f)
    if kind == "crop":
        im = crop(src, resolve(shot["rect"], f), (W, H))
    elif kind == "split":
        im = split(src, [resolve(r, f) for r in shot["rects"]], accent)
    else:
        im = full(src)
    a = np.asarray(im).astype(np.float32)
    if kind == "crop" and shot.get("spot"):
        x, y, w, h = resolve(shot["rect"], f)
        x = min(max(x, 0), PW - w)
        cx = (shot["spot"] - x) / w * W
        hw = shot.get("spotw", 62) / w * W
        dd = np.abs(np.arange(W, dtype=np.float32) - cx)
        m = np.clip((dd - hw) / (hw * 0.6), 0, 1)
        m = m * m * (3 - 2 * m)
        a = a * (1 - 0.55 * m)[None, :, None]
    if shot.get("dim"):
        a *= 1.0 - shot["dim"]
    a = shake(a, push[f] * shot.get("shake", 1.0), f)
    g = shot.get("glitch", 2)
    if t_in < g:
        a = glitch(a, f, 1.0 - t_in / max(1, g))
    fl = shot.get("flash", 0.0)
    if fl > 0 and t_in < 4:
        a = a + (255 - a) * fl * (1 - t_in / 4.0) ** 2
    return finish(words(a, f), f)

_hud = {}
def hud(a, f):
    bar = int(f / FPB / 4) + 1
    if bar not in _hud:
        lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        d = ImageDraw.Draw(lay)
        fm = font(FONT_MONO, 22)
        d.text((W - 300, 58), "BAR %02d / 32   128 BPM" % bar, font=fm, fill=(230, 235, 245, 170))
        d.text((W - 200, H - 70), "swtdr34mz", font=fm, fill=(230, 235, 245, 150))
        _hud.clear()
        _hud[bar] = np.asarray(lay).astype(np.float32)
    a = over(a, _hud[bar])
    # the progress line in the colour of the fader
    p = int(W * f / NF)
    col = np.array([BLUE[i] + (PINK[i] - BLUE[i]) * fpos[min(f, NF - 1)] for i in range(3)], np.float32)
    a[H - 6:H - 2, :p] = a[H - 6:H - 2, :p] * 0.3 + col * 0.7
    return a

# ------------------------------------------------------------------------------------------------ render
def render_section(i, f0, f1, path):
    tmp = path + ".part.mp4"
    p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (W, H),
                          "-r", str(FPS), "-i", "-", "-c:v", "libx264", "-crf", "17", "-preset", "veryfast",
                          "-pix_fmt", "yuv420p", "-r", str(FPS), tmp], stdin=subprocess.PIPE)
    for f in range(f0, f1):
        a = frame(f)
        beat = f / FPB
        if 12 <= beat < 120:
            a = hud(a, f)
        p.stdin.write(np.clip(a, 0, 255).astype(np.uint8).tobytes())
    p.stdin.close()
    if p.wait() == 0:
        os.replace(tmp, path)
    else:
        raise SystemExit("ffmpeg failed in section %d" % i)

if __name__ == "__main__" and STILLS:
    for f in STILL_FRAMES:
        a = frame(f)
        if 12 <= f / FPB < 120:
            a = hud(a, f)
        Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(FILM, "still_%05d.jpg" % f), quality=90)
        print("still", f)
    sys.exit(0)

if __name__ == "__main__":
    work = os.path.join(FILM, "sections")
    os.makedirs(work, exist_ok=True)
    bounds = [int(round(b * 8 * FPB)) for b in range(17)]
    bounds[-1] = NF
    files = []
    for i in range(16):
        path = os.path.join(work, "s%02d.mp4" % i)
        files.append(path)
        if (not ONLY and not os.path.exists(path)) or i in ONLY:
            render_section(i, bounds[i], bounds[i + 1], path)
            print("section", i, "done", flush=True)
    with open(os.path.join(work, "list.txt"), "w") as f:
        for p in files:
            f.write("file '%s'\n" % os.path.abspath(p))
    video = os.path.join(work, "video.mp4")
    subprocess.check_call(["ffmpeg", "-y", "-loglevel", "error", "-f", "concat", "-safe", "0", "-i", os.path.join(work, "list.txt"), "-c", "copy", video])
    # the sound: as the plugin played it, brought to YouTube's loudness
    subprocess.check_call(["ffmpeg", "-y", "-loglevel", "error", "-i", video, "-i", os.path.join(FILM, "audio.wav"), "-map", "0:v", "-map", "1:a",
                           "-c:v", "copy", "-af", "loudnorm=I=-14:TP=-1.0:LRA=9", "-ar", "48000", "-c:a", "aac", "-b:a", "320k", "-shortest", OUT])
    print("done:", OUT)
