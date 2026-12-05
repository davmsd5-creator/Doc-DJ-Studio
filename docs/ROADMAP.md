# Feuille de route

Chaque étape est compilée, testée et validée avant de passer à la suivante.

| Étape | Contenu | État |
| --- | --- | --- |
| 1 | Création du projet JUCE / CMake | Jalon 1, en validation |
| 2 | Configuration Windows et macOS (compilation automatique) | Jalon 1, en validation |
| 3 | Premier moteur audio fonctionnel | À venir |
| 4 | Création des deux decks | À venir |
| 5 | Lecture de fichiers audio | À venir |
| 6 | Mixer et routage audio | À venir |
| 7 | Sortie Master et préécoute casque | À venir |
| 8 | Manual BPM Input | À venir |
| 9 | External Master Clock | À venir |
| 10 | Synchronisation et alignement de phase (avec Key Lock) | À venir |
| 11 | Interface graphique (waveforms, jog façon Serato, dessin original) | À venir |
| 12 | Bibliothèque musicale | À venir |
| 13 | Analyse BPM et Beatgrid | À venir |
| 14 | Stems Engine | À venir |
| 15 | Stems Pads | À venir |
| 16 | Stem Mixer | À venir |
| 17 | Effets DJ | À venir |
| 17 bis | Sampler (présent dans la maquette) | À venir |
| 18 | MIDI Learn | À venir |
| 19 | Tests avec le Pioneer DDJ-FLX10 | À venir |
| 20 | Optimisation CPU et stabilité | À venir |
| 21 | Versions Windows et macOS à partager | À venir |

## Jalon 1 : critères d'acceptation

- [ ] GitHub Actions est vert sur macOS et Windows.
- [ ] L'application s'ouvre sur le Mac (Apple Silicon) sans plantage.
- [ ] L'application s'ouvre sur un PC Windows 10 ou 11 sans plantage.
- [ ] La fenêtre se redimensionne sans déformer la mise en page.
- [ ] Les tests passent.
- [ ] Aucun élément ne fait semblant de fonctionner.

Une fois validé : tag `v0.1.0`, publication dans Releases, puis étape 3.
