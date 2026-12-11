"""KICK / HI-HAT : NMF contrainte par bandes (référence du code C++) contre un simple filtre séparateur."""
import numpy as np, soundfile as sf, sys, os
from scipy.signal import butter, sosfiltfilt
SR = 44100; NFFT = 2048; HOP = 512
def stft(x):
    w = np.hanning(NFFT + 1)[:-1]; xp = np.pad(x, (NFFT // 2, NFFT // 2), mode='reflect')
    T = 1 + len(x) // HOP; idx = np.arange(NFFT)[None, :] + HOP * np.arange(T)[:, None]
    return np.fft.rfft(xp[idx] * w, axis=-1).T
def istft(X, n):
    w = np.hanning(NFFT + 1)[:-1]; fr = np.fft.irfft(X.T, NFFT, axis=-1) * w
    y = np.zeros(NFFT + HOP * (X.shape[1] - 1)); ws = np.zeros_like(y)
    for t in range(X.shape[1]): y[t * HOP:t * HOP + NFFT] += fr[t]; ws[t * HOP:t * HOP + NFFT] += w * w
    return (y / np.maximum(ws, 1e-8))[NFFT // 2:NFFT // 2 + n]

def nmf_split(drums, iters=80, per=3):
    """drums (2, L) -> kick, hihat (2, L). Composantes : per kicks (< 1,5 kHz), per charleston (> 4 kHz), per autres."""
    X = [stft(c) for c in drums]; V = (np.abs(X[0]) + np.abs(X[1])) / 2 + 1e-9
    F, T = V.shape; f = np.arange(F) * SR / NFFT
    rng = np.random.default_rng(1)
    W = rng.uniform(0.5, 1.0, (F, 3 * per))
    for j in range(per):
        W[:, j] *= np.where(f < 1500, np.exp(-f / 300), 0)               # kick
        W[:, per + j] *= np.where(f > 4000, 1.0, 0)                        # charleston
        W[:, 2 * per + j] *= np.where(f > 120, np.exp(-f / 6000), 0.05)   # caisse claire et le reste
    H = rng.uniform(0.5, 1.0, (3 * per, T)) * V.mean()
    for _ in range(iters):
        WH = W @ H + 1e-9
        H *= (W.T @ (V / WH)) / (W.sum(0)[:, None] + 1e-9)
        WH = W @ H + 1e-9
        W *= ((V / WH) @ H.T) / (H.sum(1)[None, :] + 1e-9)
        n = W.sum(0) + 1e-9; W /= n; H *= n[:, None]
    parts = [W[:, k * per:(k + 1) * per] @ H[k * per:(k + 1) * per] for k in range(3)]
    P = [p ** 2 for p in parts]; S = sum(P) + 1e-12
    out = []
    for k in range(2):
        M = P[k] / S
        out.append(np.stack([istft(M * Xc, drums.shape[1]) for Xc in X]))
    return out

def crossover(drums):
    lo = butter(4, 150, 'low', fs=SR, output='sos'); hi = butter(4, 6000, 'high', fs=SR, output='sos')
    return sosfiltfilt(lo, drums), sosfiltfilt(hi, drums)

def sdr(r, e): return 10 * np.log10(np.sum(r ** 2) / np.sum((r - e) ** 2))
if __name__ == '__main__':
    D = '/tmp/evalout/mixes/drumparts'
    k, s, h = [sf.read(os.path.join(D, n + '.wav'), always_2d=True)[0].T for n in ('kick', 'snare', 'hat')]
    drums = k + s + h
    for name, fn in [('filtre', crossover), ('NMF', nmf_split)]:
        ek, eh = fn(drums)
        print(f'{name:7s} kick SDR {sdr(k, ek):5.1f} dB | hi-hat SDR {sdr(h, eh):5.1f} dB | reste {sdr(s, drums - ek - eh):5.1f} dB')
