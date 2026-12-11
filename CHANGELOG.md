# Journal des versions

Toutes les évolutions notables de DOC DJ STUDIO sont notées ici.

## [1.1.0] - Feuille de route V1.1 : performance, stems de qualité, sampler

### Ajouté

- **Écran réorganisé** (ergonomie proche de VirtualDJ) : waveforms en haut, decks A (bleu) et B (rose)
  de part et d'autre du mixer, **zone de pads sous chaque deck**, effets sous le mixer, explorateur et
  bibliothèque en bas, **banque de samples** à droite (avec les onglets STEMS et BPM / HORLOGE).
- **4 onglets de 8 pads par deck**, indépendants : HOT CUES, STEMS, STEMS+FX, SAMPLER. Un voyant au-dessus
  de chaque pad. Les pads partent à l'appui. Mode **DÉPLACER** : glisser un pad sur un autre pour les
  échanger (sans les déclencher), disposition gardée par onglet et par deck, **↺** pour revenir à l'origine.
- **HOT CUES** : CUE 1 à 8 (poser, sauter, effacer par Maj+clic ou clic droit), heure du point sur le pad,
  points gardés avec le morceau.
- **STEMS** : VOCAL, MELODY, BASS, ACAPELLA, KICK, HI-HAT, FX (effet sur une source choisie), INSTRUMENTAL.
  Un pad pressé sans stems lance leur préparation.
- **STEMS+FX** : 8 pads réglables (clic droit) : effet, source (VOCAL, INSTRU, ENSEMBLE), durée, ou une
  fonction STEMS. Réglages gardés.
- **Sampler personnel** : banques de 8 pads (créer, renommer, supprimer), import depuis le Mac (bouton ou
  glisser-déposer, aussi depuis la bibliothèque), renommer, remplacer, supprimer, volume et couleur par pad,
  tempo du son. Départ immédiat. **Synchro** sur le Deck A, le Deck B ou le Master : le son est étiré au
  bon tempo sans changer sa hauteur, en arrière-plan, sans jamais retarder le départ.
- **BPM modifiable** près du jog : cliquer, taper le tempo, Entrée (le pitch et sa plage suivent).
- **Explorateur** : bibliothèque (tous les morceaux, historique, playlists) et dossiers du Mac
  (Musique, Bureau, Documents, Téléchargements, dossier personnel, disques).
- **Raccourcis clavier** (bouton Clavier) : Q = CUE 1 du Deck A par défaut, toutes les autres actions
  réglables (pads des 4 onglets, PLAY, CUE, SYNC des deux decks).
- **Effets routés** : chaque unité d'effets et chaque pad d'effet agit sur la voix (VOCAL), l'instrumental
  (INSTRU) ou tout le deck (ENSEMBLE), réellement dans le moteur audio.
- **Préparer les stems à l'avance** (menu de la bibliothèque) : séparation en arrière-plan, un deck qui
  attend ses stems passe toujours devant.
- Réglages gardés d'un lancement à l'autre : effets, plage de pitch, Key Lock, Quantize, horloge,
  volume du sampler, onglets, raccourcis.

### Changé

- **Séparation des stems, nouvelle génération** (mesures dans docs/STEMS.md) :
  - QUALITÉ MAXIMALE (par défaut sur Mac) : voix par **BS-RoFormer** (poids « viperx »), recodé en C++ ;
  - QUALITÉ RAPIDE : voix par UVR-MDX-NET **Voc FT** et **Kim Vocal 2** (tranches recouvertes, débruitage,
    minimum spectral) ;
  - batterie et basse cherchées dans l'instrumental (sans la voix) ; **kick et charleston** séparés par NMF ;
  - cache refait (Ogg 320 kbit/s, une version par qualité).
- Pads MIDI du DDJ-FLX10 : PAD FX 1 = onglet STEMS, SAMPLER = banque du deck.

### Retiré

- Les 8 pads à côté des jogs et l'ancien panneau SAMPLER (remplacés par les zones de pads et la banque).

## [1.0.0] - Étapes 20 et 21 : stabilité, version à partager

### Ajouté

- Tests de charge et de robustesse du rendu audio (voir docs/TESTING.md).
- Guide de premiers pas dans le README, licences des bibliothèques à jour.

### Changé

- Key Lock : un seul redémarrage par bloc audio (les autres attendent un bloc, sans coupure) :
  le pire bloc est presque deux fois plus léger.
- Sortie protégée : un bloc qui contiendrait une valeur folle sort en silence.

## [0.10.0] - Étapes 18 et 19 : MIDI Learn et Pioneer DDJ-FLX10

### Ajouté

- **MIDI** : les contrôleurs branchés sont ouverts tout seuls. Bouton **MIDI** en haut de l'écran :
  dernier message reçu, liste des commandes et de leur message, **Apprendre** (on choisit une commande,
  puis on touche le bouton ou le fader du contrôleur), Effacer le lien, Tout effacer.
- **Préréglage Pioneer DDJ-FLX10** (liste officielle des messages MIDI) : decks, jogs, tempo, pads
  (HOT CUE, BEAT LOOP, BEAT JUMP, SAMPLER, PAD FX 1 = pads stems), mixer, BEAT FX, BROWSE / LOAD,
  ACTIVE PART (stems). Il se met tout seul au premier branchement du DDJ-FLX10.
- LED du contrôleur rallumées par le logiciel (PLAY, CUE, SYNC, hot cues, boucle, effets…).
- Bouton **Library** en haut : agrandit ou réduit la bibliothèque.
- macOS : ONNX Runtime est signé avant l'application (sinon Xcode refusait de signer l'app).

## [0.9.0] - Étapes 17 et 17 bis : effets et sampler

### Ajouté

- **EFFETS** : 2 unités (FX 1 sur le Deck A, FX 2 sur le Deck B ; bouton A/B pour changer).
  ECHO, REVERB, FLANGER, PHASER, ROLL (répète un bout de temps), CRUSH. Durée en temps (◀ ▶, de 1/8 à 8),
  calée sur le BPM du deck ; bouton de dosage ; ON. L'écho et la réverbération finissent leur traîne.
- **SAMPLER** : 8 pads au Master avec 8 sons de départ (HORN, SIREN, LASER, BOOM, RISER, SCRATCH, CLAP, DROP)
  fabriqués par le logiciel. Clic droit : charger un son, son de départ, vider. On peut glisser un fichier
  sur un pad. Volume du sampler. Les choix sont gardés d'un lancement à l'autre.

## [0.8.0] - Étapes 14 à 16 : stems

### Ajouté

- **Stems** : bouton PRÉPARER dans le STEMS MIXER. Le morceau du deck est séparé en Vocals, Melody,
  Bass et Drums en arrière-plan (quelques minutes selon l'ordinateur), pendant qu'il continue de jouer.
  La première fois, les modèles (≈ 90 Mo) sont téléchargés depuis GitHub.
- Les stems préparés sont gardés sur le disque : au prochain chargement, ils sont là tout de suite.
- **STEMS MIXER** : niveau, Mute (M) et Solo (S) de chaque stem pour les decks A et B, avancement
  et temps restant, taille du cache et bouton « Vider ».
- **Pads STEMS** sur chaque deck (bouton CUE / STEM à gauche des pads) : pads 1 à 4 = couper
  Vocals, Melody, Bass, Drums ; pads 5 à 8 = solo.
- Windows : ONNX Runtime est livré à côté de l'application (fichiers .dll dans le zip).

## [0.7.0] - Étapes 12 et 13 : bibliothèque musicale et analyse

### Ajouté

- **Bibliothèque** (en bas de l'écran) : « Importer… » ajoute des dossiers entiers (sous-dossiers compris)
  ou des morceaux ; on peut aussi les glisser dessus. Titre, artiste, album et genre viennent des tags.
- Recherche sur plusieurs mots (titre, artiste, album, genre, tonalité), tri en cliquant sur les colonnes
  (Titre, Artiste, BPM, Tonalité, Durée, Genre, Lectures).
- **Historique** des morceaux joués et **playlists** (clic droit sur un morceau : ajouter à une playlist).
- Double-clic sur un morceau : chargé sur le premier deck à l'arrêt. On peut aussi le glisser sur un deck.
- **Analyse** automatique en arrière-plan : BPM (0,01 près), grille des temps et tonalité (Camelot, ex. 8A · Am).
  Les morceaux importés sont analysés un par un ; celui qu'on charge sur un deck passe en premier.
- Le deck retrouve la grille, la tonalité et les hot cues d'un morceau déjà joué ; ce qu'on modifie
  (hot cues, BPM, grille) est enregistré.
- Bouton ⤢ : bibliothèque agrandie.

## [0.6.0] - Étapes 8 à 11 : tempo, horloge Master, SYNC, Key Lock, waveforms et jog

### Ajouté

- **Pitch** : fader de pitch par deck (vers le bas = plus rapide), plages ±6 à ±50 %, double-clic = 0 %.
- **BPM du morceau** (bouton BPM) : saisie au 0,01 près, ×2, ×½, « un temps tombe ici » pour caler la grille.
- **Horloge Master** (panneau BPM MANUEL · MASTER CLOCK) : Interne, Deck A, Deck B ou Externe.
  En Externe, le BPM du DJ précédent se saisit ou se tape (TAP) ; chaque TAP cale aussi la phase.
  Flash des 4 temps, PHASE ◀ / ▶ pour ajuster la phase à l'oreille.
- **SYNC** et **MASTER** sur chaque deck : le deck en SYNC prend le tempo de l'horloge (ou ×2 / ×½
  pour rester dans la plage), cale sa phase et la garde. Hors de la plage, il ne bouge pas et l'écrit.
- **Key Lock** (bouton KEY) : le tempo change, la tonalité reste (Signalsmith Stretch, licence MIT).
- **Waveforms** des deux decks qui défilent (graves, médiums, aigus ; grille des temps, CUE, hot cues,
  boucle) ; glisser = scratch, molette = zoom. Vue du morceau entier dans chaque deck (clic = aller à).
- **Jog** inspiré de Serato (dessin original) : anneau de progression, alerte rouge 30 s avant la fin,
  repère qui tourne à 33⅓ tours/min, hot cues sur l'anneau, BPM et pitch au centre.
  Clic + rotation = scratch, molette = nudge.
- **8 hot cues** (Maj+clic pour effacer), **boucles** (LOOP 1/8 à 32 temps, ½, ×2, IN, OUT,
  EXIT/RELOOP), **saut de temps** ◀ ▶, **quantize** (Q).
- Fichiers passés au lancement (« Ouvrir avec ») chargés sur les decks A puis B.

### Vérifié

- Tests automatiques (Linux) : voir docs/TESTING.md, section « Étapes 8 à 11 ».

## [0.5.0] - Étapes 6 et 7 : mixer, sortie Master et casque

### Ajouté

- **Mixer** pour les decks A et B : gain d'entrée (TRIM, ±12 dB), EQ isolateur 3 bandes (HI, MID, LOW :
  coupure totale à gauche, +6 dB à droite ; graves sous 250 Hz, aigus au-dessus de 2,5 kHz), filtre
  (passe-bas à gauche, passe-haut à droite, neutre au centre), volume de voie, crossfader avec courbe
  MIX (douce) ou SCRATCH (franche), volume Master. Double-clic sur un bouton : retour au réglage neutre.
- Vu-mètres par voie et Master ; **protection** contre la saturation du Master (rien ne change sous
  -1 dBFS, jamais au-dessus de 0 dBFS) avec un voyant « PROTECTION ».
- Tous les réglages sont lissés : aucun clic quand on bouge un bouton ou un fader d'un coup.
- **Casque** : bouton CUE par voie (écoute avant le volume de la voie), mélange CUE ↔ Master,
  volume du casque. Le casque sort sur les sorties 3 et 4 quand la carte son en a au moins 4
  (c'est le cas du DDJ-FLX10) ; elles sont ouvertes automatiquement. La barre d'état l'indique.
- Tests : correspondances des boutons, niveau neutre, coupure et gain de chaque bande d'EQ, filtre,
  volumes, crossfader, THRU, protection, casque, absence de clic, aucune allocation dans le rendu complet.

### Vérifié

- Linux : rendu à 4 sorties enregistré ; le Master porte le deck, le casque porte la voie en CUE
  (au volume du casque), rien quand aucune voie n'est en CUE.

## [0.4.0] - Étape 5 : lecture des morceaux

### Ajouté

- Lecture sur les decks A et B : **PLAY/PAUSE** et **CUE** comme sur une platine CDJ (en lecture, CUE
  revient au point CUE et met en pause ; à l'arrêt, CUE pose le point CUE et fait écouter tant qu'on
  appuie ; PLAY pendant l'écoute continue la lecture).
- Temps écoulé et restant (en rouge dans les 30 dernières secondes), barre de position : cliquer ou
  glisser pour se déplacer, repère orange du point CUE.
- Lecture à n'importe quelle fréquence de carte son (interpolation cubique), sans clic : fondus de
  4 ms au départ et à l'arrêt, fondu enchaîné quand on saute en pleine lecture, fondu à la fermeture.
- Sécurité : on ne peut ni charger ni éjecter un morceau sur un deck qui joue.
- Remise des morceaux au thread audio sans verrou ; un morceau remplacé n'est libéré qu'une fois que
  le thread audio ne le lit plus.
- Tests : lecture à l'identique, changement de fréquence (44,1 → 48 kHz), pause/reprise sans clic,
  comportement du CUE, sauts en fondu, fin du morceau, libération des morceaux, aucune allocation
  avec deux decks en lecture.

### Vérifié

- Linux : morceau MP3 joué de bout en bout et enregistré à la sortie (220 Hz à gauche, 330 Hz à droite,
  comme dans le fichier), CUE et saut par la barre de position, aucun clic mesuré.

## [0.3.0] - Étape 4 : les deux decks

### Ajouté

- Deck A et Deck B : chargement d'un morceau avec le bouton **Charger…** ou par glisser-déposer
  depuis un dossier. Le bouton se souvient du dernier dossier ouvert pendant la session.
- Le morceau est décodé en entier en mémoire, en arrière-plan (2 threads de priorité basse), avec une
  barre d'avancement ; l'interface et le son restent fluides. **Annuler** arrête un chargement,
  **Éjecter** retire le morceau.
- Infos affichées : titre (nom du fichier, les tags arriveront avec la bibliothèque), durée, format,
  fréquence, mono ou stéréo, bits pour les formats sans perte, dossier.
- Formats : MP3, WAV, AIFF, FLAC, OGG et Opus sur macOS et Windows ; M4A/AAC/ALAC sur macOS seulement.
- Messages clairs en cas de problème : fichier introuvable, format non reconnu ou fichier abîmé,
  fichier sans son, morceau trop long (512 Mo de son décodé au plus, soit environ 25 min à 44,1 kHz),
  mémoire insuffisante.
- Architecture : 4 emplacements de decks (2 utilisés), module `DeckManager`.
- Tests : décodage exact des fichiers WAV (16, 24 et 32 bits flottants), AIFF et FLAC, MP3 (durée,
  niveau, note, ordre des canaux), mono copié sur les deux canaux, erreurs, annulation, avancement,
  chargement en arrière-plan, remplacement, éjection et fermeture pendant un chargement.

### Pas encore là

- Pas de lecture : Play, Cue, jog et pitch arrivent à partir de l'étape 5.

### Vérifié

- Linux (machine de développement) : chargement réel de MP3 et FLAC par la fenêtre « Charger… »,
  progression, erreur sur un faux MP3, fermeture de l'application en plein chargement (0,2 s,
  sans fuite de mémoire dans la version Debug).
- macOS et Windows : à vérifier par DOC ART.

## [0.2.0] - 2026-12-05 - Étape 3 : premier moteur audio

### Ajouté

- Moteur audio : au lancement, l'application ouvre la sortie audio (celle choisie la dernière fois si elle
  est branchée, sinon celle du système) et y joue du silence. Aucune entrée audio, donc aucune demande
  d'accès au micro.
- Onglet **Settings** : fenêtre « Réglages audio » pour choisir le pilote, la sortie (carte son, contrôleur),
  les canaux, la fréquence et le tampon. Les libellés de JUCE sont traduits en français.
- Bouton **Son de test** : un « la » (440 Hz) à −18 dBFS sur la sortie Master, avec un fondu de 10 ms au
  départ et à l'arrêt (pas de clic), y compris quand on ferme la fenêtre ou l'application.
  Il s'arrête aussi dès que la sortie redémarre (autre sortie, autre réglage, contrôleur débranché) :
  une sortie démarre toujours en silence. Dans ce cas, c'est la sortie elle-même qui s'arrête :
  la coupure est nette et un petit clic est possible.
- Le choix de la sortie audio est enregistré dans un fichier de réglages et repris au lancement suivant.
- Barre d'état : vraie sortie audio, fréquence, tampon, latence, charge du moteur, décrochages
  (quand le pilote les compte) ; le détail s'affiche dans la bulle d'aide.
- File de commandes sans verrou entre l'interface et le thread audio.
- Tests : file sans verrou (dont 200 000 commandes entre deux threads), son de test (niveau, fréquence,
  fondus, absence de clic, indépendance à la taille des blocs), rendu hors ligne, **aucune allocation
  mémoire dans le rendu audio**, textes de la barre d'état, enregistrement des réglages, traductions.
- Les compilations des branches d'étape (`etape-*`) passent aussi par GitHub Actions.

### Vérifié

- Linux (machine de développement) : sortie audio ALSA enregistrée de bout en bout, son de test mesuré
  à −18,00 dBFS et 440,00 Hz, silence exact avant et après, aucun saut plus grand qu'une sinusoïde normale ;
  réglage du tampon gardé après un redémarrage.
- macOS 26.5.1, Apple Silicon (test de DOC ART) : le DDJ-FLX10 est détecté et utilisé comme sortie
  (44,1 kHz, tampon de 512 échantillons), le son de test fonctionne.
- macOS et Windows sur GitHub : compilation sans avertissement dans notre code, tests, et test d'ouverture.
- Windows sur un vrai PC : pas encore testé.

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
