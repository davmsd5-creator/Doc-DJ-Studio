# Banc d'essai de la séparation des stems

Scripts Python qui ont servi à choisir les modèles de la version 1.1 (résultats : docs/STEMS.md).
Ils ne font pas partie de l'application. Chemins de travail : /tmp/evalout, /tmp/stems (à adapter).

1. `make_mixes.py <dossier audio librosa/data> <sortie>` : mélanges avec vérité terrain
   (voix LibriSpeech, instruments réels, batterie et basse de synthèse) et pistes « à vide ».
2. `mdx_eval.py <config>…` : séparation MDX-Net (ONNX Runtime), recouvrement, débruitage.
3. `roformer_ref.py` : BS-RoFormer avec le code de référence PyTorch (ZFTurbo, MIT).
4. `score.py <config>…` : SDR, SIR (fuites), SAR (artefacts) avec museval, fuites sur les pistes à vide.
   `a|b` = minimum spectral de deux estimations, `a+b` = moyenne, `a~2` = masque de Wiener.
5. `drumsplit.py` : KICK / HI-HAT, NMF contre filtre séparateur.
6. `roformer_reference.py` : une tranche de 8 s et les étapes intermédiaires, pour vérifier le
   BS-RoFormer écrit en C++ (test « BS-RoFormer en C++ », variables DOCDJ_ROFORMER_CKPT et DOCDJ_ROFORMER_REF).
