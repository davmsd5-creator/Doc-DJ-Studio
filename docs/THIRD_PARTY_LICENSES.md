# Licences des bibliothèques utilisées

| Bibliothèque | Version | Utilisation | Licence |
| --- | --- | --- | --- |
| [JUCE](https://github.com/juce-framework/JUCE) | 9.0.6 | Application (audio, MIDI, interface) | Double licence AGPLv3 / licence JUCE ; utilisée ici sous **AGPLv3** |
| [Catch2](https://github.com/catchorg/Catch2) | 3.16.1 | Tests uniquement, non distribué avec l'application | Boost Software License 1.0 |
| [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) | 1.4.0 | Key Lock (étape 10) | MIT |
| [signalsmith-linear](https://github.com/Signalsmith-Audio/linear) | 0.6.6 | Calcul pour Signalsmith Stretch | MIT |
| [SQLite](https://sqlite.org) | celle du système (macOS) ou winsqlite3 (Windows) | Bibliothèque musicale (étape 12) | Domaine public |
| [TagLib](https://github.com/taglib/taglib) | 2.0.2 | Tags des morceaux (étape 12) | LGPL 2.1 / MPL 1.1 (au choix) |
| [utfcpp](https://github.com/nemtrif/utfcpp) | avec TagLib | Texte UTF-8 pour TagLib | Boost Software License 1.0 |
| [pocketfft](https://github.com/mreineck/pocketfft) | branche cpp | STFT des stems (étape 14) | BSD 3 clauses |
| [ONNX Runtime](https://github.com/microsoft/onnxruntime) | 1.22.0 | Séparation des stems (étape 14), livré à côté de l'application | MIT |

Les modèles de séparation MDX-Net (KUIELab, Music Demixing Challenge 2021) ne sont pas livrés avec
l'application : ils sont téléchargés au premier usage depuis le dépôt public d'Ultimate Vocal Remover
(`TRvlvr/model_repo`) et vérifiés par empreinte. Ils servent ici pour un usage personnel.
