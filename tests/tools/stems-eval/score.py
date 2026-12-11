"""Mesures : SDR global, SIR/SAR (museval, fenêtres de 1 s), fuite sur pistes sans voix / sans instruments."""
import numpy as np, soundfile as sf, os, sys, glob, warnings, museval
warnings.filterwarnings('ignore')
MIX = '/tmp/evalout/mixes'; EST = '/tmp/evalout/est'; SR = 44100

def load(m, s): return sf.read(os.path.join(MIX, m, s + '.wav'), dtype='float32', always_2d=True)[0].T
def est(cfg, m):
    """cfg : 'a' | 'a+b' (moyenne) | 'a|b' (min. spectral) | 'X~w' (masque de Wiener sur X)."""
    if '~' in cfg:
        base, p = cfg.split('~'); v = est(base, m); mix = load(m, 'mix'); return wiener(mix, v, float(p))
    if '+' in cfg: return np.mean([est(c, m) for c in cfg.split('+')], 0)
    if '|' in cfg: return minspec([est(c, m) for c in cfg.split('|')])
    return np.load(os.path.join(EST, cfg.split('@')[0] if cfg == 'roformer' else cfg, m + '.npy'))

def _stft(x): import librosa; return np.stack([librosa.stft(c, n_fft=2048, hop_length=512) for c in x])
def _istft(X, n): import librosa; return np.stack([librosa.istft(c, hop_length=512, length=n) for c in X])
def minspec(vs):
    S = [_stft(v) for v in vs]; out = S[0]
    for s in S[1:]: out = np.where(np.abs(s) < np.abs(out), s, out)
    return _istft(out, vs[0].shape[1])
def wiener(mix, v, p):
    V = _stft(v); I = _stft(mix - v); X = _stft(mix)
    M = np.abs(V) ** p / (np.abs(V) ** p + np.abs(I) ** p + 1e-10)
    return _istft(M * X, mix.shape[1])

def sdr(ref, e): return 10 * np.log10(np.sum(ref ** 2) / (np.sum((ref - e) ** 2) + 1e-12) + 1e-12)
def score(cfg, full=True):
    rows = []
    for m in sorted(os.path.basename(d) for d in glob.glob(MIX + '/T*')):
        mix = load(m, 'mix'); v = load(m, 'vocals'); e = est(cfg, m)[:, :mix.shape[1]]
        r = [sdr(v, e), sdr(mix - v, mix - e)]
        if full:
            refs = np.stack([v.T, (mix - v).T]); ests = np.stack([e.T, (mix - e).T])
            S, I, SIR, SAR, _ = museval.metrics.bss_eval(refs, ests, window=np.inf, hop=np.inf, compute_permutation=False)
            r += [np.nanmedian(SIR[0]), np.nanmedian(SAR[0])]
        rows.append(r)
    leak = []
    for m in sorted(os.path.basename(d) for d in glob.glob(MIX + '/N*')):
        p = os.path.join(EST, cfg, m + '.npy')
        if not ('+' in cfg or '|' in cfg or '~' in cfg) and not os.path.exists(p): continue
        mix = load(m, 'mix'); e = est(cfg, m)[:, :mix.shape[1]]
        x = mix - e if 'voix' in m else e
        leak.append(10 * np.log10(np.sum(x ** 2) / np.sum(mix ** 2)))
    return np.array(rows), leak

if __name__ == '__main__':
    full = os.environ.get('FULL', '1') == '1'
    print('config'.ljust(34), 'SDRvoix SDRinst', 'SIRvoix SARvoix' if full else '', '| fuite N1..N6 (dB)')
    for cfg in sys.argv[1:]:
        r, leak = score(cfg, full)
        per = ' '.join(f'{x:5.1f}' for x in r[:, 0])
        print(cfg.ljust(34), ' '.join(f'{x:7.2f}' for x in r.mean(0)), '|', ' '.join(f'{x:6.1f}' for x in leak), '| SDRvoix par test:', per, flush=True)
