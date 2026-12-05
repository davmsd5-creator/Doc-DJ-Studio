# Feuille de route

Chaque étape est compilée, testée et validée avant de passer à la suivante.

| Étape | Contenu | État |
| --- | --- | --- |
| 1 | Création du projet JUCE / CMake | Fait (v0.1.0) |
| 2 | Configuration Windows et macOS (compilation automatique) | Fait (v0.1.0) |
| 3 | Premier moteur audio fonctionnel | En validation (v0.2.0) |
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

## Jalon 1 (étapes 1 et 2) : validé le 5 décembre 2026

- [x] GitHub Actions est vert sur macOS et Windows.
- [x] L'application s'ouvre sur le Mac (Apple Silicon, macOS 26.5.1).
- [x] L'application se lance 15 secondes sans planter sur les machines macOS et Windows de GitHub.
- [ ] L'application s'ouvre sur un vrai PC Windows 10 ou 11 : à tester dès que possible.
- [x] La disposition ne se chevauche à aucune taille de fenêtre (tests automatiques).
- [x] Les tests passent.
- [x] Aucun élément ne fait semblant de fonctionner.

## Étape 3 : premier moteur audio (en validation)

- [x] La sortie audio s'ouvre au lancement et joue du silence, sans entrée audio.
- [x] Settings : choix du pilote, de la sortie, des canaux, de la fréquence et du tampon.
- [x] Son de test 440 Hz à −18 dBFS, avec fondus, coupé à la fermeture de la fenêtre.
- [x] Le choix de la sortie est gardé d'un lancement à l'autre.
- [x] Barre d'état avec les vraies informations audio.
- [x] Tests automatiques, dont l'absence d'allocation mémoire dans le rendu audio.
- [x] Chaîne complète vérifiée sous Linux : son enregistré, mesuré à −18,00 dBFS et 440,00 Hz, sans clic.
- [ ] GitHub Actions vert sur macOS et Windows.
- [ ] DOC ART entend le son de test sur son Mac.
- [ ] DOC ART entend le son de test sur la sortie du DDJ-FLX10 (s'il est branché au Mac).
- [ ] Windows sur un vrai PC : à tester dès que possible.
