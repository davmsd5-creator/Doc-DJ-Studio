"""Une tranche de 8 s passée dans BS-RoFormer (PyTorch) : entrée, sortie et étapes intermédiaires (référence du C++)."""
import sys, os, yaml, numpy as np, soundfile as sf, torch
REPO, CKPT, CFG, OUT = sys.argv[1:5]
sys.path.insert(0, REPO)
from models.bs_roformer.bs_roformer import BSRoformer
cfg = yaml.load(open(CFG), Loader=yaml.FullLoader)
model = BSRoformer(**cfg['model']); model.load_state_dict(torch.load(CKPT, map_location='cpu', weights_only=True)); model.eval()
torch.set_num_threads(os.cpu_count())
mix = sf.read('/tmp/evalout/mixes/T3_voix_melodies/mix.wav', dtype='float32', always_2d=True)[0].T
x = np.ascontiguousarray(mix[:, 44100:44100 + 352800] * 2.0)
grabs = {}
def hook(name):
    def f(m, i, o): grabs[name] = o.detach().numpy().copy()
    return f
model.band_split.register_forward_hook(hook('bandsplit'))
model.layers[0][0].register_forward_hook(hook('time0'))
model.layers[0][1].register_forward_hook(hook('freq0'))
model.final_norm.register_forward_hook(hook('final'))
model.mask_estimators[0].register_forward_hook(hook('mask'))
with torch.inference_mode():
    y = model(torch.tensor(x)[None])[0].numpy().reshape(-1, 352800)[-2:]
x.astype('<f4').tofile(os.path.join(OUT, 'input.f32'))
y.astype('<f4').tofile(os.path.join(OUT, 'output.f32'))
for k, v in grabs.items():
    v.astype('<f4').tofile(os.path.join(OUT, k + '.f32')); print(k, v.shape)
print('ok', y.shape, float(np.abs(y).max()))
