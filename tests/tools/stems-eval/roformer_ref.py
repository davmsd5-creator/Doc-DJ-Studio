"""Référence PyTorch BS-RoFormer (viperx 12.97) — même découpage que ZFTurbo (fenêtres à fondu, recouvrement 2)."""
import sys, os, time, yaml, numpy as np, soundfile as sf, torch
REPO, CKPT, CFG = sys.argv[1], sys.argv[2], sys.argv[3]
sys.path.insert(0, REPO)
from models.bs_roformer.bs_roformer import BSRoformer
cfg = yaml.load(open(CFG), Loader=yaml.FullLoader)
model = BSRoformer(**cfg['model'])
sd = torch.load(CKPT, map_location='cpu', weights_only=True)
if 'state_dict' in sd: sd = sd['state_dict']
model.load_state_dict(sd); model.eval()
torch.set_num_threads(os.cpu_count())
MIX = '/tmp/evalout/mixes'; EST = '/tmp/evalout/est/roformer'
os.makedirs(EST, exist_ok=True)

def demix(mix, chunk=352800, num_overlap=2):
    mix = torch.tensor(mix, dtype=torch.float32)
    fade = chunk // 10; step = chunk // num_overlap; border = chunk - step; L0 = mix.shape[-1]
    win = torch.ones(chunk); win[:fade] = torch.linspace(0, 1, fade); win[-fade:] = torch.linspace(1, 0, fade)
    if L0 > 2 * border and border > 0: mix = torch.nn.functional.pad(mix[None], (border, border), mode='reflect')[0]
    res = torch.zeros_like(mix); cnt = torch.zeros_like(mix); i = 0
    with torch.inference_mode():
        while i < mix.shape[1]:
            part = mix[:, i:i + chunk]; n = part.shape[-1]
            part = torch.nn.functional.pad(part[None], (0, chunk - n), mode='reflect' if n > chunk // 2 else 'constant')[0]
            x = model(part[None])[0]
            x = x.reshape(-1, x.shape[-1])[-2:]
            w = win.clone()
            if i == 0: w[:fade] = 1
            elif i + step >= mix.shape[1]: w[-fade:] = 1
            res[:, i:i + n] += x[..., :n] * w[:n]; cnt[:, i:i + n] += w[:n]
            i += step
    y = (res / cnt).numpy()
    if L0 > 2 * border and border > 0: y = y[:, border:-border]
    return y

for name in sys.argv[4:]:
    p = os.path.join(EST, name + '.npy')
    if os.path.exists(p): continue
    t0 = time.time()
    mix = sf.read(os.path.join(MIX, name, 'mix.wav'), dtype='float32', always_2d=True)[0].T
    np.save(p, demix(mix).astype(np.float32))
    print(name, round(time.time() - t0, 1), 's', flush=True)
