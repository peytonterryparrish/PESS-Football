"""v0.26 sounds that land on the contact. The old recordings had 30-325 ms of quiet in front of the hit (a pass was heard 111 ms after
the boot met the ball, the net 220 ms, the post 325 ms) and a pass peaked at 0.07 of full scale. Here: the old ones cut to the hit and
levelled where they are good, layered with a synthesised thump and slap where they are thin, and new ones for the packs. Nothing sampled
from anywhere else. Fixed seeds.   python -I Tools/ue/synth_audio26.py -> ArtWork/audio26/*.wav ; import: Tools/ue/run_py.sh Tools/ue/import_audio26.py"""
import os, wave
import numpy as np
SR = 44100
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SRC, OUT = os.path.join(ROOT, "ArtWork", "audio"), os.path.join(ROOT, "ArtWork", "audio26")
os.makedirs(OUT, exist_ok=True)

def read(n):
    with wave.open(os.path.join(SRC, n + ".wav")) as w: return np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2).astype(float) / 32768
def write(n, a, peak):
    a = np.asarray(a, float)
    if a.ndim == 1: a = np.stack([a, a], 1)
    a = a - a.mean(0)
    k = min(len(a) // 4, int(.02 * SR)); a[-k:] *= np.linspace(1, 0, k)[:, None]
    f = min(44, len(a)); a[:f] *= np.linspace(0, 1, f)[:, None]
    a *= peak / np.abs(a).max()
    with wave.open(os.path.join(OUT, n + ".wav"), "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((a * 32767).astype(np.int16).tobytes())
def T(s): return np.arange(int(s * SR)) / SR
def noise(s, lo, hi, r):
    n = int(s * SR); f = np.fft.rfftfreq(n, 1 / SR)
    g = 1 / (1 + (lo / np.maximum(f, 1)) ** 4) / (1 + (f / hi) ** 4)
    x = np.fft.irfft(np.fft.rfft(r.standard_normal(n)) * g, n); return x / x.std()
def add(a, b, at=0.):
    i = int(at * SR); n = max(len(a), i + len(b)); o = np.zeros((n,) + a.shape[1:]); o[:len(a)] += a; o[i:i + len(b)] += b; return o
def hit_at(a, frac=.35, lead=.002):
    """cut the quiet in front of the hit"""
    m = np.abs(a.mean(1)); e = np.sqrt(np.convolve(m ** 2, np.ones(110) / 110, "same")); i = max(0, int(np.argmax(e > e.max() * frac)) - 55 - int(lead * SR)); return a[i:]
def st(m): return np.stack([m, m], 1)

def kick(r, hard, s=.32):
    """leather: a falling thump, the slap of the boot, a breath of grass. hard 0 (a tap) .. 1 (a shot)"""
    t = T(s); f0, f1 = 88 + 14 * r.random() - 18 * hard, 150 + 60 * hard
    th = np.sin(2 * np.pi * np.cumsum(f0 + f1 * np.exp(-t / .012)) / SR) * np.exp(-t / (.032 + .035 * hard))
    air = np.sin(2 * np.pi * (235 + 20 * r.random()) * t) * np.exp(-t / .026) * .35
    sl = noise(s, 700, 2600 + 2600 * hard, r) * np.exp(-t / (.0045 + .005 * hard)) * (.2 + .22 * hard)
    gr = noise(s, 2500, 7000, r) * np.minimum(1, t / .006) * np.exp(-t / .035) * .035
    return th + air + sl + gr

def ring(t, fs, ds, gs): return sum(g * np.sin(2 * np.pi * f * t + i) * np.exp(-t / d) for i, (f, d, g) in enumerate(zip(fs, ds, gs)))
def pluck(f, s, d, bright=.5):
    t = T(s); return sum(bright ** k / (k + 1) * np.sin(2 * np.pi * f * (k + 1) * t) * np.exp(-t * (1 + .6 * k) / d) for k in range(6)) * np.minimum(1, t / .002)
def note(s): return 440 * 2 ** (s / 12)
def verb(m, r, s=.7, wet=.25):
    n = int(s * SR); o = np.zeros((len(m) + n, 2)); o[:len(m)] += m[:, None]
    for c in range(2):
        ir = r.standard_normal(n) * np.exp(-np.arange(n) / (s * .22 * SR)); ir[:300] = 0; ir /= np.sqrt((ir ** 2).sum())
        L = len(m) + n; o[:, c] += wet * np.fft.irfft(np.fft.rfft(m, 2 * L) * np.fft.rfft(ir, 2 * L))[:L]
    return o

def main():
    R = lambda k: np.random.default_rng(2600 + k)
    # ---- the ball
    for i in range(3): write("s26_pass_%d" % i, kick(R(i), .3 + .08 * i), .5)
    for i in range(3): write("s26_touch_%d" % i, kick(R(10 + i), .02 + .05 * i, .18), .3)
    old = hit_at(read("kick_shot"))
    for i in range(3): write("s26_shot_%d" % i, add(st(kick(R(20 + i), .9 + .1 * i, .4)), old * .9 / np.abs(old).max()), .85)
    for i in range(2):
        r = R(30 + i); t = T(.2); write("s26_header_%d" % i, np.sin(2 * np.pi * np.cumsum(210 + 160 * np.exp(-t / .008)) / SR) * np.exp(-t / .03) + noise(.2, 500, 2200, r) * np.exp(-t / .007) * .25, .5)
    for i in range(2):
        r = R(40 + i); t = T(.26); write("s26_bounce_%d" % i, np.sin(2 * np.pi * np.cumsum(105 + 12 * i + 90 * np.exp(-t / .01)) / SR) * np.exp(-t / .04) + .3 * np.sin(2 * np.pi * 310 * t) * np.exp(-t / .018) + noise(.26, 900, 4000, r) * np.exp(-t / .02) * .07, .42)
    # gloves: a dull smack, two hands not quite together
    for i in range(2):
        r = R(50 + i); t = T(.2); a = noise(.2, 250, 1500, r) * np.exp(-t / .012) + .7 * np.sin(2 * np.pi * 145 * t) * np.exp(-t / .03); write("s26_catch_%d" % i, add(a, .6 * noise(.15, 300, 1800, r) * np.exp(-T(.15) / .012), .014), .55)
    # a slide: the grass tears and lets go
    r = R(60); t = T(.6); write("s26_slide", noise(.6, 900, 5200, r) * np.minimum(1, t / .025) * np.exp(-np.maximum(0, t - .12) / .14) * (1 + .35 * np.interp(t, T(.6)[::700], r.standard_normal(len(T(.6)[::700])))) + .5 * noise(.6, 120, 420, r) * np.exp(-t / .09), .38)
    # the net: a slap of cord and its swish as it bellies out
    r = R(70); t = T(.8); write("s26_net", noise(.8, 1500, 6500, r) * np.minimum(1, t / .012) * np.exp(-t / .13) + .5 * noise(.8, 300, 1400, r) * np.exp(-t / .04) + .3 * noise(.8, 2500, 8000, r) * np.exp(-((t - .27) / .09) ** 2), .62)
    # the woodwork: an aluminium tube
    t = T(1.1); write("s26_post", ring(t, [412, 1083, 2041, 3187, 4520], [.30, .22, .15, .09, .05], [1, .8, .5, .3, .2]) + .8 * kick(R(80), .8, 1.1), .8)
    # ---- the recordings that were good, cut to their start; the goal's roar dies away instead of being cut off
    for n, fr, pk in (("whistle_short", .25, .7), ("whistle_long", .25, .6), ("whistle_three", .25, .7), ("crowd_ooh", .10, .8), ("crowd_groan", .10, .8)):
        write("s26_" + n, hit_at(read(n), fr), pk)
    g = hit_at(read("crowd_goal"), .3); F = int(1.2 * SR); body = g[:-int(.15 * SR)]
    tail = body[-int(3.2 * SR):][::-1]                           # its own last seconds, turned round, so the two ends meet at the same level
    w = np.linspace(0, 1, F)[:, None] ** .5; joined = np.zeros((len(body) + len(tail) - F, 2)); joined[:len(body)] += body; joined[len(body) - F:len(body)] *= w[::-1]
    tl = tail.copy(); tl[:F] *= w; joined[len(body) - F:] += tl
    n = len(joined); s0 = int(3.2 * SR); env = np.ones(n); env[s0:] = np.linspace(1, 0, n - s0) ** 1.6; write("s26_crowd_goal", joined * env[:, None], .85)
    # ---- packs
    r = R(90); write("s26_pack_thud", kick(r, .5, .3) + .25 * noise(.3, 1500, 6000, r) * np.exp(-T(.3) / .03), .5)
    r = R(91); s = .62; t = T(s); cr = np.zeros(len(t))          # the foil: many tiny crackles, thicker and faster, then the rip
    for k in range(230):
        at = s * r.random() ** .65; c = noise(.012, 2500, 9000, r) * np.exp(-T(.012) / .0025) * r.uniform(.2, 1); i = int(at * SR); j = min(len(t), i + len(c)); cr[i:j] += c[:j - i]
    write("s26_pack_rustle", cr, .3)
    s = .5; t = T(s); write("s26_pack_tear", noise(s, 1800, 8500, r) * np.minimum(1, t / .01) * np.exp(-np.maximum(0, t - .17) / .06) * (.55 + .45 * np.sign(np.sin(2 * np.pi * np.cumsum(70 + 160 * t / s) / SR))), .5)
    s = 1.3; t = T(s); up = sum(np.sin(2 * np.pi * note(k + 12) * t) for k in (0, 4, 7, 12)) * np.minimum(1, t / .02) * np.exp(-t / .3)
    write("s26_pack_burst", verb(up * .25 + noise(s, 400, 7000, r) * np.exp(-t / .12) * .5 + kick(r, 1, s) * 1.2, r), .75)
    r = R(92); t = T(.16); write("s26_card_flip", noise(.16, 1200, 6500, r) * np.exp(-((t - .035) / .02) ** 2) + .5 * np.sin(2 * np.pi * 190 * t) * np.exp(-np.maximum(0, t - .06) / .02) * (t > .06), .42)
    t = T(.13); write("s26_card_fly", noise(.13, 900, 5000, r) * np.sin(np.pi * t / .13) ** 2, .22)
    # what is on the sticker: one motif, longer and brighter with its worth
    def sting(steps, gap, d, br, wet, bass):
        m = np.zeros(1)
        for i, k in enumerate(steps): m = add(m, pluck(note(k), d * 2.2, d, br) * (.8 + .2 * i / len(steps)), i * gap)
        if bass: m = add(m, pluck(note(steps[0] - 24), 1.4, .7, .3) * .8, (len(steps) - 1) * gap)
        return verb(m, R(95 + len(steps)), .4 + wet, wet)
    write("s26_card_0", sting([3, 7], .07, .16, .35, .12, 0), .4)
    write("s26_card_1", sting([3, 7, 10], .07, .22, .45, .2, 0), .5)
    write("s26_card_2", sting([3, 7, 10, 15], .075, .35, .55, .35, 1), .6)
    write("s26_card_3", sting([3, 7, 10, 15, 19, 22, 27], .08, .55, .6, .55, 1), .7)
    # coins: a sale, a prize
    m = np.zeros(1)
    for i, f in enumerate((2637, 3520, 3136)): m = add(m, ring(T(.35), [f, f * 2.76, f * 5.4], [.10, .05, .02], [1, .4, .2]), i * .055)
    write("s26_coin", m, .36)
    # the store's cloth / a sticker put down
    r = R(98); t = T(.12); write("s26_place", kick(r, .15, .12) + noise(.12, 1500, 5000, r) * np.exp(-t / .008) * .25, .35)
    for f in sorted(os.listdir(OUT)):
        w = wave.open(os.path.join(OUT, f)); a = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2) / 32768.; m = a.mean(1); e = np.sqrt(np.convolve(m ** 2, np.ones(220) / 220, "same"))
        print("%-22s %.2f s  half-peak at %4.0f ms  peak %.2f  end %.3f" % (f, len(a) / SR, np.argmax(e > e.max() * .5) / 44.1, np.abs(a).max(), np.sqrt((m[-400:] ** 2).mean()) / e.max()))
main()
