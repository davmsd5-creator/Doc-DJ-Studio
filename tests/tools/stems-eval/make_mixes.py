"""Construit les mélanges de test avec vérité terrain (voix réelles LibriSpeech + instrumentaux réels + batterie/basse synthétiques)."""
import numpy as np, soundfile as sf, librosa, sys, os
SR = 44100; DUR = 14.0; N = int(SR * DUR)
A = sys.argv[1]; OUT = sys.argv[2]
rng = np.random.default_rng(7)

def load(name, offset=0.0):
    x, sr = sf.read(os.path.join(A, name), dtype='float32', always_2d=True)
    x = x.T
    if sr != SR: x = librosa.resample(x, orig_sr=sr, target_sr=SR)
    if x.shape[0] == 1: x = np.vstack([x, x])
    s = int(offset * SR); x = x[:, s:s + N]
    if x.shape[1] < N: x = np.pad(x, ((0, 0), (0, N - x.shape[1])))
    return x

def rms(x): return np.sqrt(np.mean(x ** 2) + 1e-12)
def env(n, tau): return np.exp(-np.arange(n) / (tau * SR))

def drums(bpm=100):
    k = np.zeros(N); s = np.zeros(N); h = np.zeros((2, N))
    beat = 60 / bpm
    t = np.arange(int(0.5 * SR)) / SR
    kick = np.sin(2 * np.pi * np.cumsum(45 + 75 * np.exp(-t / 0.04)) / SR) * env(len(t), 0.18)
    kick[:60] += np.linspace(0.6, 0, 60) * rng.standard_normal(60)
    sn_n = rng.standard_normal(len(t)); sn_n = np.convolve(sn_n, [1, -0.6], 'same')
    snare = 0.7 * sn_n * env(len(t), 0.07) + 0.5 * np.sin(2 * np.pi * 185 * t) * env(len(t), 0.05)
    th = np.arange(int(0.12 * SR))
    hat = np.diff(rng.standard_normal(len(th) + 1)) * env(len(th), 0.018) * 0.35
    i = 0
    while True:
        pos = int(i * beat / 2 * SR)
        if pos >= N: break
        step = i % 8
        def put(dst, src, p, g=1.0):
            e = min(N, p + len(src)); dst[p:e] += g * src[:e - p]
        if step in (0, 3, 4): put(k, kick, pos)
        if step in (2, 6): put(s, snare, pos)
        put(h[0], hat, pos, 0.8); put(h[1], hat, pos, 1.0)
        i += 1
    return np.vstack([k, k]), np.vstack([s, s]), h

def heavy_bass(bpm=100):
    notes = [41.2, 41.2, 49.0, 55.0, 41.2, 65.4, 55.0, 49.0]
    beat = 60 / bpm; y = np.zeros(N); ph = 0.0; f = notes[0]
    for n in range(N):
        target = notes[int(n / (SR * beat)) % len(notes)]
        f += (target - f) * 0.002
        ph += f / SR
        y[n] = np.tanh(2.5 * (np.sin(2 * np.pi * ph) + 0.35 * np.sin(4 * np.pi * ph)))
    from scipy.signal import butter, lfilter
    bb, aa = butter(4, 220 / (SR / 2)); y = lfilter(bb, aa, y)
    return np.vstack([y, y])

def pitch(x, steps): return np.vstack([librosa.effects.pitch_shift(c, sr=SR, n_steps=steps) for c in x])

def reverb(x):
    n = int(2.0 * SR); ir = rng.standard_normal((2, n)) * env(n, 0.35)
    ir[:, :int(0.02 * SR)] = 0; ir /= np.sqrt(np.sum(ir ** 2, 1, keepdims=True))
    from scipy.signal import fftconvolve
    wet = np.vstack([fftconvolve(x[0], ir[0])[:N], fftconvolve(x[1], ir[1])[:N]])
    return x + wet * (0.7 * rms(x) / rms(wet))

def at(x, ref, db): return x * (rms(ref) / rms(x)) * 10 ** (db / 20)

v1 = load('198-209-0000.hq.ogg'); v2 = load('3436-172162-0000.hq.ogg'); v3 = load('5703-47212-0000.hq.ogg')
vibe = load('Kevin_MacLeod_-_Vibe_Ace.hq.ogg', 20); dnb = load('admiralbob77_-_Choice_-_Drum-bass.hq.ogg', 5)
rag = load('442789__lena-orsa__happy-music-pistachio-ice-cream-ragtime.hq.ogg', 20)
hung = load('Hungarian_Dance_number_5_-_Allegro_in_F_sharp_minor_(string_orchestra).hq.ogg', 10)
waltz = load('147793__setuniman__sweet-waltz-0i-22mi.hq.ogg', 10)
k, s, h = drums(); dr = k + s + h; bass = heavy_bass()

def save(name, voc, drm, bas, oth):
    stems = {'vocals': voc, 'drums': drm, 'bass': bas, 'other': oth}
    mix = sum(stems.values()); g = 0.8 / np.max(np.abs(mix))
    os.makedirs(os.path.join(OUT, name), exist_ok=True)
    for kk, vv in list(stems.items()) + [('mix', mix)]:
        sf.write(os.path.join(OUT, name, kk + '.wav'), (vv * g).T, SR, subtype='FLOAT')
Z = np.zeros((2, N))
voc = v1; save('T1_voix_batterie', voc, at(dr, voc, 0), Z, Z)
voc = v2; save('T2_voix_basse_lourde', voc, at(k, voc, -2), at(bass, voc, 2), Z)
voc = v3; save('T3_voix_melodies', voc, Z, Z, at(hung, voc, 0))
voc = v1 + at(pitch(v2, 4) * [[1.0], [0.5]], v1, -6) + at(pitch(v3, -5) * [[0.5], [1.0]], v1, -6)
save('T4_voix_choeurs', voc, Z, Z, at(vibe, voc, 0))
voc = reverb(v2); save('T5_voix_reverb', voc, Z, Z, at(rag, voc, 0))
voc = v3; inst = at(vibe, voc, 0) + at(dr, voc, -2) + at(bass, voc, -1) + at(waltz, voc, -3)
f = rms(voc) / rms(inst) * 10 ** (3 / 20)
save('T6_dense', voc, at(dr, voc, -2) * f, at(bass, voc, -1) * f, (at(vibe, voc, 0) + at(waltz, voc, -3)) * f)
for nm, x in [('N1_vibe', vibe), ('N2_drumbass', dnb), ('N3_ragtime', rag), ('N4_cordes', hung), ('N5_valse', waltz)]:
    save(nm, Z, Z, Z, x)
save('N6_voix_seule', v1, Z, Z, Z)
# Pistes de vérité terrain pour KICK / HI-HAT (batterie synthétique seule).
os.makedirs(os.path.join(OUT, 'drumparts'), exist_ok=True)
for nm, x in [('kick', k), ('snare', s), ('hat', h)]:
    sf.write(os.path.join(OUT, 'drumparts', nm + '.wav'), x.T, SR, subtype='FLOAT')
print('ok')
