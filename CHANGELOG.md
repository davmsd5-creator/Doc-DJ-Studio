# Journal des versions

Toutes les évolutions notables de DOC DJ STUDIO sont notées ici.

## [0.1.0] - 2026-12-05 - Jalon 1

### Ajouté

- Projet CMake avec JUCE 9.0.6 et C++20, compilé automatiquement pour macOS (Apple Silicon + Intel) et Windows 64 bits.
- Fenêtre principale redimensionnable, thème sombre DOC, taille minimale 1280 x 720 (réduite sur les petits écrans).
- Disposition de l'écran d'après la maquette : waveforms, Deck A, mixer, Deck B, bibliothèque, BPM manuel,
  Stems Mixer, effets, sampler. Chaque zone affiche « À venir » et son étape.
- Barre du haut : logo, onglets (seul « Decks » est actif), horloge, bouton « À propos ».
- Barre d'état : version, système, processeur, état de l'audio.
- Fenêtre « À propos » : version, licence AGPLv3, lien vers le code source, version de JUCE.
- Tests automatiques (Catch2) : constantes, version, textes accentués, disposition de l'écran.
- Test d'ouverture automatique : à chaque compilation, l'application est lancée 15 secondes sur les machines
  macOS et Windows de GitHub, et doit tenir sans planter.
- Documentation : architecture, feuille de route, règles temps réel, fiches de décision.

### Vérifié

- macOS 26.5.1, Apple Silicon : l'application s'ouvre (test de DOC ART).
- Windows : compilation, tests et test d'ouverture sur la machine Windows de GitHub. Pas encore testé sur un vrai PC.
