"""Séparation MDX-Net généralisée (recouvrement, débruitage) + cache des estimations vocales."""
import numpy as np, onnxruntime as ort, soundfile as sf, os, sys, glob, time
M = '/tmp/stems'; MIX = '/tmp/evalout/mixes'; EST = '/tmp/evalout/est'
MODELS = {  # nom: (fichier, n_fft, dim_f, dim_t, compensate, cible)
    'kuielab': ('kuielab_a_vocals.onnx', 6144, 2048, 512, 1.035, 'vocals'),
    'vocft': ('UVR-MDX-NET-Voc_FT.onnx', 7680, 3072, 256, 1.021, 'vocals'),
    'kim2': ('Kim_Vocal_2.onnx', 7680, 3072, 256, 1.009, 'vocals'),
    'hq4': ('UVR-MDX-NET-Inst_HQ_4.onnx', 5120, 2560, 256, 1.0, 'inst'),
    'hq5': ('UVR-MDX-NET-Inst_HQ_5.onnx', 5120, 2560, 256, 1.0, 'inst'),
    'kdrums': ('kuielab_a_drums.onnx', 4096, 2048, 512, 1.035, 'vocals'),
    'kbass': ('kuielab_a_bass.onnx', 16384, 2048, 512, 1.035, 'vocals'),
}
HOP = 1024

def stft(x, n_fft):  # x: (2, L) -> (2, F, T) centre=True, réflexion
    w = (0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n_fft) / n_fft)).astype(np.float32)
    xp = np.pad(x, ((0, 0), (n_fft // 2, n_fft // 2)), mode='reflect')
    T = 1 + x.shape[1] // HOP
    idx = np.arange(n_fft)[None, :] + HOP * np.arange(T)[:, None]
    return np.fft.rfft(xp[:, idx] * w, axis=-1).transpose(0, 2, 1)

def istft(X, n_fft, length):
    w = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n_fft) / n_fft)
    fr = np.fft.irfft(X.transpose(0, 2, 1), n_fft, axis=-1) * w
    T = X.shape[2]; total = n_fft + HOP * (T - 1)
    y = np.zeros((X.shape[0], total)); ws = np.zeros(total)
    for t in range(T):
        y[:, t * HOP:t * HOP + n_fft] += fr[:, t]; ws[t * HOP:t * HOP + n_fft] += w * w
    p = n_fft // 2
    return y[:, p:p + length] / np.maximum(ws[p:p + length], 1e-8)

_sess = {}
def session(name):
    if name not in _sess:
        _sess.clear()
        o = ort.SessionOptions(); o.intra_op_num_threads = os.cpu_count(); o.enable_cpu_mem_arena = False
        _sess[name] = ort.InferenceSession(os.path.join(M, MODELS[name][0]), o, providers=['CPUExecutionProvider'])
    return _sess[name]

def run_chunk(name, seg, denoise, zero_low):
    f, n_fft, dim_f, dim_t, comp, tgt = MODELS[name]
    S = stft(seg, n_fft)[:, :dim_f]
    spec = np.empty((1, 4, dim_f, dim_t), np.float32)
    spec[0, 0::2] = S.real; spec[0, 1::2] = S.imag
    if zero_low: spec[:, :, :3] = 0
    s = session(name); nm = s.get_inputs()[0].name
    out = s.run(None, {nm: spec})[0]
    if denoise: out = 0.5 * out - 0.5 * s.run(None, {nm: -spec})[0]
    R = np.zeros((2, n_fft // 2 + 1, dim_t), np.complex64)
    R[:, :dim_f] = out[0, 0::2] + 1j * out[0, 1::2]
    return istft(R, n_fft, seg.shape[1])

def separate(name, mix, overlap=0.5, denoise=True, zero_low=True, legacy=False):
    """Retourne l'estimation de la voix (compensée) pour un mélange (2, L)."""
    f, n_fft, dim_f, dim_t, comp, tgt = MODELS[name]
    chunk = HOP * (dim_t - 1); trim = n_fft // 2; gen = chunk - 2 * trim; L = mix.shape[1]
    if legacy:  # méthode actuelle de DOC DJ STUDIO 1.0 : blocs contigus, bords coupés
        pad = gen - L % gen
        mp = np.concatenate([np.zeros((2, trim)), mix, np.zeros((2, pad + trim))], 1)
        out = [run_chunk(name, mp[:, i:i + chunk], denoise, zero_low)[:, trim:chunk - trim] for i in range(0, L + pad, gen)]
        y = np.concatenate(out, 1)[:, :L]
    else:  # recouvrement pondéré par une fenêtre de Hann (méthode UVR)
        pad = gen + trim - L % gen
        mp = np.concatenate([np.zeros((2, trim)), mix, np.zeros((2, pad))], 1)
        step = int((1 - overlap) * chunk)
        res = np.zeros_like(mp); div = np.zeros(mp.shape[1])
        for i in range(0, mp.shape[1], step):
            e = min(i + chunk, mp.shape[1]); seg = mp[:, i:e]
            if e - i < chunk: seg = np.pad(seg, ((0, 0), (0, chunk - (e - i))))
            w = np.hanning(e - i)
            res[:, i:e] += run_chunk(name, seg, denoise, zero_low)[:, :e - i] * w; div[i:e] += w
        y = (res / np.maximum(div, 1e-8))[:, trim:trim + L]
    y = y * comp
    return y if tgt == 'vocals' else mix - y

def cached(cfg, mixname, **kw):
    p = os.path.join(EST, cfg, mixname + '.npy')
    if os.path.exists(p): return np.load(p)
    mix = sf.read(os.path.join(MIX, mixname, 'mix.wav'), dtype='float32', always_2d=True)[0].T
    src = kw.pop('source', None)
    if src: mix = mix - np.mean([np.load(os.path.join(EST, c, mixname + '.npy')) for c in src.split('+')], 0)[:, :mix.shape[1]]
    y = separate(cfg.split('@')[0], mix, **kw)
    os.makedirs(os.path.dirname(p), exist_ok=True); np.save(p, y.astype(np.float32)); return y

CONFIGS = {
    'kuielab@legacy': dict(legacy=True, denoise=False, zero_low=False),
    'vocft@o50': dict(overlap=0.5, denoise=False),
    'vocft@o50d': dict(overlap=0.5, denoise=True),
    'kim2@o50d': dict(overlap=0.5, denoise=True),
    'hq4@o50d': dict(overlap=0.5, denoise=True),
    'hq5@o50d': dict(overlap=0.5, denoise=True),
    'kdrums@mix': dict(legacy=True, denoise=False, zero_low=False),
    'kbass@mix': dict(legacy=True, denoise=False, zero_low=False),
    'kdrums@inst': dict(overlap=0.5, denoise=True, zero_low=False, source='vocft@o50d+kim2@o50d'),
    'kbass@inst': dict(overlap=0.5, denoise=True, zero_low=False, source='vocft@o50d+kim2@o50d'),
}
ONLY = os.environ.get('ONLY')
if __name__ == '__main__':
    mixes = sorted(os.path.basename(d) for d in glob.glob(MIX + '/[TN]*'))
    for cfg in sys.argv[1:]:
        t0 = time.time()
        for m in mixes:
            if ONLY and not any(m.startswith(o) for o in ONLY.split(',')): continue
            cached(cfg, m, **dict(CONFIGS[cfg]))
        print(cfg, 'done', round(time.time() - t0, 1), 's', flush=True)
