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
| 8 | Manual BPM Input | Fait (v0.6.0) |
| 9 | External Master Clock | Fait (v0.6.0) |
| 10 | Synchronisation et alignement de phase (avec Key Lock) | Fait (v0.6.0) |
| 11 | Interface graphique (waveforms, jog façon Serato, dessin original) | Fait (v0.6.0) |
| 12 | Bibliothèque musicale | Fait (v0.7.0) |
| 13 | Analyse BPM et Beatgrid | Fait (v0.7.0) |
| 14 | Stems Engine | Fait (v0.8.0) |
| 15 | Stems Pads | Fait (v0.8.0) |
| 16 | Stem Mixer | Fait (v0.8.0) |
| 17 | Effets DJ | Fait (v0.9.0) |
| 17 bis | Sampler (présent dans la maquette) | Fait (v0.9.0) |
| 18 | MIDI Learn | Fait (v0.10.0) |
| 19 | Tests avec le Pioneer DDJ-FLX10 | Préréglage fait (v0.10.0), essai sur le contrôleur à faire |
| 20 | Optimisation CPU et stabilité | Fait (v1.0.0) |
| 21 | Versions Windows et macOS à partager | Fait (v1.0.0) |
| V1.1 | Pads de performance, stems de qualité, sampler, routage des effets | Fait (v1.1.0), essais de DOC ART à faire |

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

## Étapes 8 à 11 : tempo, horloge Master, SYNC, Key Lock, interface

- [x] BPM du morceau saisi à la main (0,01 près), ×2, ×½, grille calée « un temps tombe ici ».
- [x] Pitch par fader (plages ±6, 8, 10, 16, 25, 50 %), pitch bend, nudge au jog.
- [x] Horloge Master : Interne, Deck A, Deck B, Externe (BPM du DJ précédent saisi ou tapé, TAP),
      flash des temps, décalage de phase ◀ / ▶.
- [x] SYNC : tempo exact, ou ×2 / ×½ ; hors de la plage, le deck ne bouge pas et le dit.
      Phase calée au moment du SYNC ou du PLAY, puis tenue (correction de ±2 % au plus).
- [x] Key Lock (Signalsmith Stretch, MIT), sans retard entre le son et la position.
- [x] Waveforms 3 bandes qui défilent (grille, CUE, hot cues, boucle), vue du morceau entier.
- [x] Jog inspiré de Serato : anneau de progression, alerte de fin, repère à 33⅓ tours/min, hot cues ;
      scratch à la souris (jog ou waveform), nudge à la molette.
- [x] 8 hot cues, boucles (auto 1/8 à 32 temps, IN/OUT, ½, ×2, EXIT/RELOOP), saut de temps, quantize.
- [x] Morceaux passés au lancement (« Ouvrir avec ») chargés sur les decks A et B.
- [x] Tests : calculs de tempo, TAP, SYNC (tempo et phase, hors plage), horloge externe, Key Lock
      (note gardée, son calé sur la position), hot cues, boucles (avec et sans Key Lock), jog,
      waveform, aucune allocation dans le rendu.
- [ ] Essai par DOC ART sur son Mac.

## Étapes 12 et 13 : bibliothèque et analyse

- [x] Bibliothèque SQLite (dans le dossier de l'application) : import de dossiers et de morceaux
      (bouton ou glisser-déposer), tags lus avec TagLib, recherche, tri par colonne.
- [x] Historique (morceaux joués), playlists (créer, renommer, supprimer, ajouter, retirer).
- [x] Charger un morceau : double-clic (premier deck à l'arrêt), menu, ou glisser vers un deck.
- [x] Un morceau chargé entre dans la bibliothèque ; sa grille, sa tonalité et ses hot cues reviennent
      au prochain chargement ; les hot cues et la grille modifiés sont enregistrés.
- [x] Analyse en arrière-plan : BPM au 0,01 près, grille (le 1er temps), tonalité (notation Camelot).
      Un morceau chargé sur un deck passe en priorité ; un BPM saisi à la main n'est pas écrasé.
- [x] Bibliothèque agrandie (bouton ⤢) à la place des decks.
- [x] Tests : base (ajout, mise à jour, recherche, tri, analyse, hot cues, historique, playlists,
      retrait), tags, import d'un dossier ; analyse sur des morceaux de synthèse (5 tempos de 93,5 à 174 BPM,
      un motif piège avec basse en impulsions, La mineur, Ré majeur).
- [ ] Essai par DOC ART avec sa propre musique (précision du BPM et de la grille sur de vrais morceaux).

## Étapes 14 à 16 : stems

- [x] Séparation en arrière-plan avec MDX-Net (KUIELab) par ONNX Runtime : Vocals, Drums, Bass ;
      Melody = original − (Vocals + Drums + Bass), donc la somme des 4 redonne toujours le morceau.
- [x] Modèles téléchargés une fois (≈ 90 Mo, vérifiés par empreinte), cache des stems sur disque
      (Ogg Vorbis ≈ 224 kbit/s) : un morceau déjà préparé retrouve ses stems tout de suite.
- [x] Le morceau joue normalement pendant la séparation ; les stems arrivent sans coupure.
- [x] Pads STEMS sur chaque deck (1-4 : couper Vocals, Melody, Bass, Drums ; 5-8 : solo).
- [x] STEMS MIXER : préparer / annuler, avancement et temps restant, niveau, Mute, Solo, cache (taille, vider).
- [x] Tests : STFT aller-retour (4096, 6144, 16384), découpage en tranches sans trace aux jointures,
      vraie séparation des 3 modèles sur un mélange de synthèse (fait à la main : les modèles ne sont pas
      sur GitHub), cache écrit puis relu, Melody = le reste, lecture des stems sans allocation.
- [ ] Essai par DOC ART sur son Mac (temps de séparation, qualité sur ses morceaux).

## Étapes 17 et 17 bis : effets et sampler

- [x] 2 unités d'effets (FX 1, FX 2), chacune sur le Deck A ou B, avant la voie du mixer :
      ECHO, REVERB, FLANGER, PHASER, ROLL, CRUSH ; durée en temps (1/8 à 8) calée sur le BPM du deck ;
      dosage ; l'écho et la réverbération laissent finir leur traîne.
- [x] Sampler 8 pads (au Master, avant le volume Master et la protection) : 8 sons de départ fabriqués
      par le logiciel, chargement d'un fichier (menu ou glisser-déposer), volume ; choix gardés.
- [x] Tests : chaque effet change le son puis s'efface, écho sur le temps (0,25 s à 120 BPM, à 1 ms),
      sampler (jouer, rejouer, fin), aucune allocation.
- [ ] Essai par DOC ART : réglage des effets à l'oreille.

## Étapes 18 et 19 : MIDI Learn et DDJ-FLX10

- [x] Contrôleurs MIDI ouverts tout seuls (et rebranchés à chaud, vérifié toutes les 2 s).
- [x] Fenêtre MIDI (bouton MIDI en haut) : contrôleurs, dernier message reçu, toutes les commandes
      avec leur message, « Apprendre » (MIDI Learn), « Effacer le lien », préréglage DDJ-FLX10, « Tout effacer ».
- [x] Réglage gardé dans `midi-mapping.xml` (dossier de l'application).
- [x] Préréglage Pioneer DDJ-FLX10 d'après la liste officielle des messages MIDI (E1) : decks A et B
      (lecture, CUE, SYNC, MASTER, KEY SYNC → Key Lock, tempo 14 bits, jog scratch et nudge, boucles,
      saut de 4 temps, quantize, ACTIVE PART → stems), pads (HOT CUE, BEAT LOOP, BEAT JUMP, SAMPLER,
      PAD FX 1 → pads stems), mixer (faders, TRIM, EQ, COLOR → filtre, CUE casque, crossfader,
      HEADPHONES MIX), BEAT FX (ON, LEVEL/DEPTH, BEAT ◀ ▶, choix de l'effet et de la voie), BROWSE et LOAD.
      Il se met tout seul quand un DDJ-FLX10 est branché et qu'aucun réglage n'est enregistré.
- [x] LED rallumées par le logiciel : PLAY, CUE, SYNC, MASTER, KEY, QUANTIZE, boucle, hot cues, ACTIVE PART,
      CUE casque, BEAT FX ON, pads du sampler.
- [x] Tests : préréglage (messages officiels), faders 14 bits, jog, boutons, effets, stems, bibliothèque, MIDI Learn.
- [ ] Essai par DOC ART avec son DDJ-FLX10 : sens et vitesse du jog (5760 crans par tour supposés),
      LED, VOLUME MASTER et casque (réglés par le contrôleur lui-même, pas par le logiciel).

## Étapes 20 et 21 : stabilité et version 1.0

- [x] Test de charge : 2 decks avec Key Lock, stems, SYNC, 2 effets et le sampler : ≈ 3,5 % d'un cœur
      en moyenne (Linux, machine de développement).
- [x] Un seul départ de Key Lock par bloc audio (le calcul le plus lourd) : le pire bloc passe de 56 %
      à 31 % du temps disponible (tampon de 256).
- [x] Test de robustesse : 20 000 commandes et réglages au hasard (sauts, boucles, hot cues, SYNC,
      Key Lock, scratch, stems, effets) : jamais de valeur folle ni au-dessus de 0 dBFS, aucune allocation.
- [x] Sécurité de sortie : un bloc qui contiendrait une valeur folle sort en silence.
- [x] Version 1.0.0 prête et compilée par GitHub Actions (macOS universel avec ONNX Runtime dans l'app,
      Windows 64 bits avec ses .dll), guide de premiers pas dans le README.
- [ ] Publication dans Releases : le tag v1.0.0 n'a pas pu être envoyé depuis la session de Claude ;
      DOC ART le crée depuis GitHub (Releases → Draft a new release → tag v1.0.0 sur main → Publish).
- [ ] Essais de DOC ART (Mac, DDJ-FLX10, vraie musique), puis corrections.

## Version 1.1 (feuille de route V1.1)

- [x] Interface : waveforms en haut, decks sans pads, BPM modifiable près du jog, mixer central,
      zone de pads par deck, effets sous le mixer, explorateur, bibliothèque, banque de samples.
- [x] 4 onglets × 8 pads par deck (HOT CUES, STEMS, STEMS+FX, SAMPLER), voyants, pads déplaçables.
- [x] Hot cues : poser, sauter, effacer, état, gardés avec le morceau ; touche Q = CUE 1 (réglable).
- [x] STEMS : VOCAL, MELODY, BASS, ACAPELLA, KICK, HI-HAT, FX, INSTRUMENTAL, dans le moteur.
- [x] Moteur de stems : banc d'essai (6 mélanges avec vérité terrain + pistes à vide), choix mesuré
      (docs/STEMS.md), BS-RoFormer en C++ (qualité maximale), MDX-Net amélioré (qualité rapide),
      batterie et basse sans la voix, kick et charleston, préparation à l'avance, cache.
- [x] STEMS+FX : 8 pads réglables et gardés.
- [x] Sampler : banques, import, glisser-déposer, renommer, remplacer, supprimer, volume, couleurs,
      départ immédiat, synchro Deck A / Deck B / Master avec étirement sans changer la hauteur.
- [x] Effets routés VOCAL / INSTRU / ENSEMBLE (vérifié par un test du moteur).
- [x] Sauvegarde : hot cues, dispositions, samples, banques, effets, préférences, réglages des decks.
- [x] Tests automatiques (voir docs/TESTING.md), compilation macOS et Windows.
- [ ] Essais de DOC ART sur son Mac (vraie musique, DDJ-FLX10), puis corrections.

Limites connues : voir docs/STEMS.md (fuites restantes dans les cas difficiles, charleston partiel,
temps de calcul de la qualité maximale) et le compte rendu de la version.
