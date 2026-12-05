# Journal des versions

Toutes les évolutions notables de DOC DJ STUDIO sont notées ici.

## [0.1.0] - Jalon 1 (en cours de validation)

### Ajouté

- Projet CMake avec JUCE 9.0.6 et C++20, compilé automatiquement pour macOS (Apple Silicon + Intel) et Windows 64 bits.
- Fenêtre principale redimensionnable, thème sombre DOC, taille minimale 1280 x 720 (réduite sur les petits écrans).
- Disposition de l'écran d'après la maquette : waveforms, Deck A, mixer, Deck B, bibliothèque, BPM manuel,
  Stems Mixer, effets, sampler. Chaque zone affiche « À venir » et son étape.
- Barre du haut : logo, onglets (seul « Decks » est actif), horloge, bouton « À propos ».
- Barre d'état : version, système, processeur, état de l'audio.
- Fenêtre « À propos » : version, licence AGPLv3, lien vers le code source, version de JUCE.
- Tests automatiques (Catch2) : constantes, version, textes accentués, disposition de l'écran.
- Documentation : architecture, feuille de route, règles temps réel, fiches de décision.
