"""v0.10.3 crowd layers, synthesised here (nothing sampled from ISS Deluxe or any other game):
  crowd_roar_loop   - the loud bed: our own crowd_loop (PixelLab, v0.5) layered denser and brighter (the 1.5-5 kHz band ISS
                      lifts when an attack is on), with a slow swelling "aah" of many detuned voices; 20 s, loops seamlessly
  crowd_clap        - a 2.5 s round of applause (after a catch or the woodwork)
  chant_clap_loop   - claps and a bass drum on a 0.55 s beat, 16 beats (8.8 s)
  chant_horn_loop   - a low horn / drone chant, 10 s
  chant_ohoh_loop   - a sung "oh-oh" terrace chant (vowel-shaped voices on a two-note tune), 9.6 s
  python -I Tools/ue/synth_audio.py   -> ArtWork/audio/<name>.wav ; then Tools/ue/run_py.sh Tools/ue/import_audio.py
Names ending in _loop are imported as looping. Deterministic (fixed seeds)."""
import os, sys, wave
import numpy as np

SR = 44100
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
OUT = os.path.join(ROOT, "ArtWork", "audio")

def read_wav(path):
    with wave.open(path) as w:
        n, ch = w.getnframes(), w.getnchannels()
        a = np.frombuffer(w.readframes(n), dtype=np.int16).astype(np.float32) / 32768.0
    return a.reshape(-1, ch) if ch > 1 else np.stack([a, a], 1)

def write_wav(name, a, rms=None):
    a = np.asarray(a, dtype=np.float32)
    if a.ndim == 1: a = np.stack([a, a], 1)
    if rms: a = a * (rms / max(1e-9, float(np.sqrt(np.mean(a ** 2)))))
    peak = float(np.max(np.abs(a)))
    if peak > 0.97: a = a * (0.97 / peak)
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((a * 32767).astype(np.int16).tobytes())
    print(name, "%.2f s" % (len(a) / SR), "rms %.3f" % float(np.sqrt(np.mean(a ** 2))))

def band_noise(n, lo, hi, rng, tilt=0.0):
    """Periodic (loop-safe) noise with energy between lo and hi Hz (FFT-shaped)."""
    f = np.fft.rfftfreq(n, 1 / SR)
    spec = (rng.standard_normal(len(f)) + 1j * rng.standard_normal(len(f)))
    g = ((f >= lo) & (f <= hi)).astype(np.float32)
    edge = 0.15
    g = np.clip(np.minimum((f - lo * (1 - edge)) / max(1, lo * edge), (hi * (1 + edge) - f) / max(1, hi * edge)), 0, 1)
    if tilt: g = g * np.power(np.maximum(f, 20) / 1000.0, tilt)
    x = np.fft.irfft(spec * g, n)
    return x / max(1e-9, np.std(x))

def shelf(x, f0, gain_db):
    """Periodic high shelf by FFT (keeps the loop seamless)."""
    n = len(x); f = np.fft.rfftfreq(n, 1 / SR)
    g = 1 + (10 ** (gain_db / 20) - 1) / (1 + (f0 / np.maximum(f, 1)) ** 2)
    return np.fft.irfft(np.fft.rfft(x, axis=0) * (g[:, None] if x.ndim > 1 else g), n, axis=0)

def bandpass_fft(x, lo, hi):
    n = len(x); f = np.fft.rfftfreq(n, 1 / SR)
    g = ((f >= lo) & (f <= hi)).astype(np.float32)
    return np.fft.irfft(np.fft.rfft(x) * g, n)

def voices(n, f0s, vowel, rng, count, jitter_cents=25, env=None):
    """A crowd of singers: each a detuned harmonic tone through two formant bands (periodic over n)."""
    t = np.arange(n) / SR
    out = np.zeros(n)
    F1, F2 = vowel
    for v in range(count):
        det = 2 ** (rng.normal(0, jitter_cents) / 1200)
        vib = 1 + 0.006 * np.sin(2 * np.pi * rng.uniform(4.5, 6.0) * t + rng.uniform(0, 6.3))
        f0 = f0s(t) * det * vib
        ph = 2 * np.pi * np.cumsum(f0) / SR
        sig = np.zeros(n)
        for h in range(1, 14):
            fh = f0 * h
            w = np.exp(-((fh - F1) / 140.0) ** 2) + 0.6 * np.exp(-((fh - F2) / 220.0) ** 2) + 0.05 / h
            sig += w * np.sin(h * ph + rng.uniform(0, 6.3))
        out += sig * rng.uniform(0.6, 1.0)
    if env is not None: out *= env
    return out / max(1e-9, np.std(out))

def loopify(x, n, fade=0.5):
    """x is longer than n: cross-fade its tail into its head so n samples loop with no seam."""
    F = int(fade * SR)
    out = x[:n].copy()
    w = np.linspace(0, 1, F)
    out[:F] = x[:F] * w + x[n:n + F] * (1 - w)
    return out

def clap(rng, length=0.06):
    n = int(length * SR)
    x = rng.standard_normal(n)
    e = np.exp(-np.arange(n) / (SR * rng.uniform(0.006, 0.014)))
    # a clap is a short burst with two or three quick reflections
    for d in (rng.uniform(0.002, 0.006), rng.uniform(0.007, 0.012)):
        k = int(d * SR); e[k:] += 0.5 * np.exp(-np.arange(n - k) / (SR * 0.008))
    return x * e

def place(buf, snd, at, gain, pan):
    n = len(buf); i = int(at * SR) % n
    for ch, g in ((0, gain * (1 - pan) * 2 ** 0.5 / 2 * 1.4), (1, gain * pan * 2 ** 0.5 / 2 * 1.4)):
        j = np.arange(i, i + len(snd)) % n   # wraps round: the loop stays seamless
        np.add.at(buf[:, ch], j, snd * g)

def main():
    os.makedirs(OUT, exist_ok=True)
    base = read_wav(os.path.join(OUT, "crowd_loop.wav"))
    rms_bed = float(np.sqrt(np.mean(base ** 2)))
    n = len(base)
    rng = np.random.default_rng(1003)

    # ---- the loud bed: three offset copies of our loop (a denser crowd), the upper band lifted 7 dB, a swelling "aah"
    dense = base + 0.8 * np.roll(base, int(5.3 * SR), 0)[:, ::-1] + 0.7 * np.roll(base, int(11.7 * SR), 0)
    dense = shelf(dense, 1500.0, 7.0)
    t = np.arange(n) / SR
    L = n / SR
    swell = 0.75 + 0.25 * np.sin(2 * np.pi * 3 * t / L) * np.sin(2 * np.pi * 2 * t / L + 1.0)
    hiss = np.stack([band_noise(n, 1500, 5000, rng), band_noise(n, 1500, 5000, rng)], 1) * 0.35
    nx = n + SR // 2
    aah = loopify(voices(nx, lambda tt: 210 + 0 * tt, (750, 1150), rng, 48, jitter_cents=60), n)
    aah2 = loopify(voices(nx, lambda tt: 300 + 0 * tt, (700, 1200), rng, 36, jitter_cents=60), n)
    chorus = (aah + 0.8 * aah2) * 0.3
    roar = dense / max(1e-9, float(np.sqrt(np.mean(dense ** 2)))) + hiss + np.stack([chorus, np.roll(chorus, 2205)], 1)
    roar *= swell[:, None]
    write_wav("crowd_roar_loop", roar, rms_bed * 1.1)

    # ---- applause, 2.5 s: hundreds of claps, thinning out
    m = int(2.5 * SR)
    ap = np.zeros((m + SR // 10, 2))
    for _ in range(900):
        at = rng.exponential(0.7)
        if at > 2.4: continue
        g = np.exp(-at / 1.2) * rng.uniform(0.3, 1.0)
        place(ap, bandpass_fft(clap(rng), 700, 6000), at, g, rng.uniform(0.15, 0.85))
    ap = ap[:m]
    fade = np.minimum(1, np.minimum(np.arange(m) / (0.03 * SR), (m - np.arange(m)) / (0.4 * SR)))
    ap += np.stack([band_noise(m, 300, 3000, rng), band_noise(m, 300, 3000, rng)], 1) * 0.05 * np.exp(-np.arange(m) / (1.3 * SR))[:, None]
    write_wav("crowd_clap", ap * fade[:, None], rms_bed * 1.4)

    # ---- the clap chant: claps on a 0.55 s beat, a bass drum with them, the crowd bed under it (16 beats = 8.8 s)
    beat = 0.55; m = int(16 * beat * SR)
    cc = np.zeros((m, 2))
    tt = np.arange(int(0.25 * SR)) / SR
    drum = np.sin(2 * np.pi * (55 + 40 * np.exp(-tt / 0.03)) * tt) * np.exp(-tt / 0.12)
    for b in range(16):
        accent = 1.0 if b % 4 == 0 else 0.8
        place(cc, drum * 0.9 * accent, b * beat, 1.0, 0.5)
        for _ in range(140):
            place(cc, bandpass_fft(clap(rng, 0.04), 800, 6000), b * beat + rng.normal(0, 0.012), 0.35 * accent * rng.uniform(0.4, 1), rng.uniform(0.1, 0.9))
    bed = np.stack([band_noise(m, 200, 4000, rng, -0.5), band_noise(m, 200, 4000, rng, -0.5)], 1) * 0.12
    write_wav("chant_clap_loop", cc + bed, rms_bed * 0.9)

    # ---- the horn drone: low brassy voices (a sawtooth's harmonics through a brass formant), slowly swelling, 10 s
    m = int(10.0 * SR); t = np.arange(m) / SR
    mx = m + SR // 2
    hn = loopify(voices(mx, lambda tt: 110 + 0 * tt, (500, 1100), rng, 24, jitter_cents=18) + 0.7 * voices(mx, lambda tt: 165 + 0 * tt, (520, 1150), rng, 18, jitter_cents=18), m)
    sw = 0.7 + 0.3 * np.sin(2 * np.pi * 2 * t / 10.0 - 1.2) ** 2
    hn = hn * sw
    bed = np.stack([band_noise(m, 200, 4000, rng, -0.5), band_noise(m, 200, 4000, rng, -0.5)], 1) * 0.25
    write_wav("chant_horn_loop", np.stack([hn, np.roll(hn, 1500)], 1) + bed, rms_bed * 0.9)

    # ---- the "oh-oh" chant: a two-note tune sung on "oh" by a crowd, 4 bars of 2.4 s
    m = int(9.6 * SR); t = np.arange(m) / SR
    # notes (semitones over D3) and their lengths in beats of 0.3 s: oh - oh - oh-oh-oh, rest
    tune = [(7, 2), (4, 2), (7, 1), (7, 1), (4, 2)]
    pitch = np.zeros(m); env = np.zeros(m)
    pos = 0.0
    for bar in range(4):
        for semi, beats in tune:
            a, b = int(pos * SR), int((pos + beats * 0.3) * SR)
            pitch[a:b] = 146.83 * 2 ** (semi / 12)
            k = np.arange(b - a) / SR; d = beats * 0.3
            env[a:b] = np.minimum(1, k / 0.05) * np.minimum(1, (d - k) / 0.08)
            pos += beats * 0.3
        pos = (bar + 1) * 2.4
    # glide the pitch a little between notes (a crowd never lands together)
    kern = np.ones(int(0.04 * SR)) / int(0.04 * SR)
    pitch = np.convolve(np.concatenate([pitch[-len(kern):], pitch]), kern, "same")[len(kern):]
    pitch[pitch < 50] = 146.83
    env = np.convolve(np.concatenate([env[-len(kern):], env]), kern, "same")[len(kern):]
    oh = voices(m, lambda tt: np.interp(tt, t, pitch), (450, 800), rng, 40, jitter_cents=30, env=env)
    oh2 = voices(m, lambda tt: np.interp(tt, t, pitch) * 2, (480, 850), rng, 20, jitter_cents=30, env=env)
    bed = np.stack([band_noise(m, 200, 4000, rng, -0.5), band_noise(m, 200, 4000, rng, -0.5)], 1) * 0.2
    sung = oh + 0.4 * oh2
    write_wav("chant_ohoh_loop", np.stack([sung, np.roll(sung, 1200)], 1) + bed, rms_bed * 0.9)

if __name__ == "__main__":
    main()
