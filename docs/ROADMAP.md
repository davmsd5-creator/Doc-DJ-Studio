# Feuille de route

Chaque étape est compilée, testée et validée avant de passer à la suivante.

| Étape | Contenu | État |
| --- | --- | --- |
| 1 | Création du projet JUCE / CMake | Fait (v0.1.0) |
| 2 | Configuration Windows et macOS (compilation automatique) | Fait (v0.1.0) |
| 3 | Premier moteur audio fonctionnel | Fait (v0.2.0) |
| 4 | Création des deux decks (chargement d'un morceau) | Fait (v0.3.0) |
| 5 | Lecture de fichiers audio (PLAY, CUE, position) | Fait (v0.4.0) |
| 6 | Mixer et routage audio | Fait (v0.5.0) |
| 7 | Sortie Master et préécoute casque | Fait (v0.5.0) |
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

## Étape 3 : premier moteur audio : validée le 5 décembre 2026

- [x] La sortie audio s'ouvre au lancement et joue du silence, sans entrée audio.
- [x] Settings : choix du pilote, de la sortie, des canaux, de la fréquence et du tampon.
- [x] Son de test 440 Hz à −18 dBFS, avec fondus, coupé à la fermeture de la fenêtre.
- [x] Le choix de la sortie est gardé d'un lancement à l'autre.
- [x] Barre d'état avec les vraies informations audio.
- [x] Tests automatiques, dont l'absence d'allocation mémoire dans le rendu audio.
- [x] Chaîne complète vérifiée sous Linux : son enregistré, mesuré à −18,00 dBFS et 440,00 Hz, sans clic.
- [x] GitHub Actions vert sur macOS et Windows (tests et test d'ouverture).
- [x] Test de DOC ART sur son Mac : le DDJ-FLX10 est détecté et utilisé comme sortie, le son de test fonctionne.
- [ ] Windows sur un vrai PC : à tester dès que possible.

## Étape 4 : les deux decks

- [x] Charger un morceau sur le Deck A et le Deck B (bouton ou glisser-déposer).
- [x] Décodage en arrière-plan avec avancement, Annuler, Éjecter.
- [x] Infos du morceau : titre (nom du fichier), durée, format, fréquence, canaux.
- [x] Messages clairs en cas d'erreur.
- [x] 4 emplacements de decks prévus, 2 utilisés.
- [x] Tests automatiques du décodage et des decks.
- [x] GitHub Actions vert sur macOS et Windows.
- [ ] DOC ART charge ses propres morceaux (MP3, WAV, FLAC, M4A) sur son Mac, par le bouton et par glisser-déposer.

## Méthode à partir de l'étape 5

À la demande de DOC ART (6 décembre 2026), les étapes 5 à 21 sont développées à la suite, sans
validation entre chaque étape ; les corrections se feront ensemble à la fin. Chaque étape reste
compilée, testée automatiquement et vérifiée sur GitHub Actions (macOS et Windows) avant la suivante.

## Étape 5 : lecture

- [x] PLAY/PAUSE, CUE façon CDJ, temps écoulé et restant, barre de position cliquable.
- [x] Sans clic (fondus), à toute fréquence de carte son.
- [x] Pas de chargement ni d'éjection sur un deck qui joue.
- [x] Tests automatiques, dont aucune allocation dans le rendu.
- [x] Chaîne complète vérifiée sous Linux (son enregistré et analysé).
- [ ] Écoute par DOC ART sur son Mac et le DDJ-FLX10.

## Étapes 6 et 7 : mixer et casque

- [x] Gain, EQ isolateur 3 bandes, filtre, volumes, crossfader (2 courbes), Master avec protection.
- [x] Vu-mètres, réglages lissés sans clic.
- [x] CUE par voie, mélange CUE/Master, volume casque, sorties 3-4 automatiques.
- [x] Tests automatiques (niveaux mesurés, aucune allocation).
- [ ] Écoute par DOC ART : Master et casque sur le DDJ-FLX10.
