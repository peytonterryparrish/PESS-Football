"""v0.31: the commentator's lines (D:/PFWork/run7/voice, made voice) trimmed, evened out, mono -> ArtWork/voice31/*.wav; Tools/ue/import_voice31.py takes them in."""
import wave, glob, os, numpy as np
for f in sorted(glob.glob('D:/PFWork/run7/voice/c31_*.wav')):
    w = wave.open(f); r = w.getframerate(); a = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(float).reshape(-1, w.getnchannels()).mean(1) / 32768
    e = np.convolve(np.abs(a), np.ones(r // 100) / (r // 100), 'same') > .010; i = np.nonzero(e)[0]; a = a[max(0, i[0] - r // 40):min(len(a), i[-1] + r // 8)]
    v = np.sqrt((a[np.abs(a) > .02] ** 2).mean()); loud = .17 if any(k in f for k in ('goal', 'champ', 'pens_in', 'save', 'pen.', 'full')) else .13; a = np.tanh(a * loud / v * 1.05) * .97
    n = r // 100; a[:n] *= np.linspace(0, 1, n); a[-n * 6:] *= np.linspace(1, 0, n * 6)
    o = wave.open('ArtWork/voice31/' + os.path.basename(f), 'w'); o.setnchannels(1); o.setsampwidth(2); o.setframerate(r); o.writeframes((a * 32767).astype(np.int16).tobytes()); o.close(); print(os.path.basename(f)[4:-4], round(len(a) / r, 2), end='  ')
