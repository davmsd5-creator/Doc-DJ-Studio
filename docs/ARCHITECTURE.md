# Architecture de DOC DJ STUDIO

Résumé technique de référence. Le dossier d'architecture complet (analyse, risques, sources) a été validé
le 5 décembre 2026 ; ce fichier en garde les décisions qui guident le code.

## Principes

- Un seul code **C++20** pour Windows et macOS, avec **JUCE 9**, **CMake** et **SQLite**.
- Le **thread audio ne fait que calculer le son**. Disque, analyse, IA et base de données tournent sur d'autres
  threads et communiquent sans verrou (voir [REALTIME_RULES.md](REALTIME_RULES.md)).
- Le moteur est dimensionné pour **4 decks** dès le départ (`kMaxDecks = 4`), avec **2 decks** actifs au début.
- Développement par jalons courts : chaque étape est compilée, testée et validée avant la suivante.
- Aucune simulation visuelle : une commande affichée doit vraiment marcher.

## Threads

| Thread | Rôle | Règle |
| --- | --- | --- |
| Audio (temps réel) | Calcule le son par blocs de 128 à 512 échantillons | Jamais d'allocation, de disque, de verrou bloquant, d'IA ni de journal |
| Interface | Dessin à 60 images/s, clics, clavier | Jamais de calcul lourd |
| Chargement | Décode les fichiers audio en mémoire | Prépare tout avant de passer le morceau au deck |
| Analyse | BPM, grille, tonalité, sonie, waveform | Priorité basse |
| Stems | Séparation IA | Priorité basse, un morceau à la fois |
| Base de données | Écritures SQLite | Écritures groupées |
| MIDI | Reçoit le contrôleur et le traduit en commandes | Jamais de calcul lourd |

- Interface et MIDI vers audio : file de commandes sans verrou, et valeurs atomiques lissées pour les faders.
- Audio vers interface : instantané atomique (position, BPM, niveaux) lu 60 fois par seconde.
- Changement de morceau : le morceau est préparé hors du thread audio, puis le deck bascule d'un coup ;
  l'ancien morceau est libéré hors du thread audio.
- Précision : son en virgule flottante 32 bits ; position de lecture et horloge en 64 bits.

## Chaîne audio

Deck (lecture, tempo, Key Lock) → Stems (4 niveaux) → Effets → Voie du mixer (gain, EQ 3 bandes, filtre, fader)
→ Crossfader → Master (limiteur) → AudioRouting → sortie Master.
En parallèle : préécoute (PFL) de chaque voie → Casque (mélange cue/master) → AudioRouting → sortie Casque.

## Modules

| Module | Rôle | Dossier |
| --- | --- | --- |
| Core | Types communs, constantes, files sans verrou, commandes | `src/Core` |
| AudioEngine | Callback audio, ordre de traitement, réception des commandes | `src/AudioEngine` |
| DeckEngine | Lecture, cue, loops, hot cues, jog, tempo, Key Lock | `src/DeckEngine` |
| DeckManager | Decks actifs, chargement en arrière-plan | `src/DeckManager` |
| MixerEngine | Gain, EQ, filtre, faders, crossfader, master, limiteur, vumètres | `src/MixerEngine` |
| AudioRouting | Bus Master et Casque vers les sorties de la carte son | `src/AudioRouting` |
| HeadphoneCue | Préécoute, mélange cue/master, Split Cue | `src/HeadphoneCue` |
| BPMEngine | Calculs BPM et pitch, plage, TAP, ×2 / ×½ | `src/BPMEngine` |
| MasterClock | Horloge de référence (4 sources) et synchronisation | `src/MasterClock` |
| BeatgridEngine | Grille des temps, quantize, phase | `src/BeatgridEngine` |
| StemsEngine | Séparation en arrière-plan, cache, mixage des 4 stems | `src/StemsEngine` |
| EffectsEngine | Unités d'effets, paramètres calés sur le BPM | `src/EffectsEngine` |
| MusicLibrary | SQLite, import, recherche, playlists, historique | `src/MusicLibrary` |
| TrackAnalyzer | BPM, grille, tonalité, sonie, waveform | `src/TrackAnalyzer` |
| MIDIManager | Périphériques, MIDI Learn, mappings, retours LED | `src/MIDIManager` |
| UserInterface | Écrans, panneaux, thème DOC | `src/UserInterface` |
| Settings | Réglages enregistrés | `src/Settings` |
| App | Démarrage, fenêtre principale | `src/App` |

Aux étapes 6-7, `App`, `Core`, `AudioEngine`, `DeckManager`, `DeckEngine`, `Mixer`, `Settings` et `UserInterface` existent. Les autres dossiers sont
créés à l'étape qui les concerne ([ROADMAP.md](ROADMAP.md)).

Dans `AudioEngine` (étape 3) :

- `AudioEngine` ouvre la sortie audio (0 entrée, 2 sorties Master) et transmet chaque bloc au rendu ;
- `AudioRenderer` est le travail du thread audio : il applique les commandes reçues, remet les sorties
  à zéro et ajoute les sources. Il ne dépend pas de la carte son, ce qui permet de le tester hors ligne ;
- `TestToneGenerator` produit le son de test ;
- `AudioStatus` décrit l'état de la sortie pour la barre d'état.

Dans `Core` : `SpscQueue` (file sans verrou, un écrivain et un lecteur) et `AudioCommand` (les commandes
de l'interface vers le thread audio).

Dans `DeckManager` (étape 4) :

- `TrackDecoder` décode un fichier en entier en mémoire (stéréo, nombres à virgule) et donne ses infos ;
- `TrackLoadingService` fait ce décodage sur 2 threads de priorité basse, avec annulation, et rend
  le résultat au thread de l'interface ;
- `Deck` garde l'état d'un deck (vide, chargement, chargé, échec) et son morceau, qui ne change plus
  une fois chargé (le thread audio pourra le lire sans verrou à l'étape 5) ;
- `DeckManager` crée les 4 emplacements de decks (2 utilisés).

Règles de dépendance :

- `Core` ne dépend que de `juce_core`.
- Les modules du moteur ignorent l'interface : ils se testent sans écran ni carte son.
- L'interface ne touche jamais le thread audio : elle passe par une façade qui envoie des commandes.
- Chaque module a ses tests.

## Manual BPM / External Master Clock

Le BPM saisi devient une horloge de référence comme les autres : **Internal**, **Deck A**, **Deck B**,
**Manual External**.

| BPM | Définition |
| --- | --- |
| Native Track BPM | BPM d'origine du morceau |
| Current Deck BPM | Native × (1 + pitch / 100) |
| External Master BPM | BPM du DJ précédent, saisi ou tapé |
| Target BPM | Tempo visé par un deck synchronisé |

```
Pitch Ratio = Target BPM ÷ Native BPM
Pitch (%)   = (Pitch Ratio − 1) × 100
Décalage de tonalité sans Key Lock (demi-tons) = 12 × log2(Pitch Ratio)
```

Exemple : Native 100,00 et Target 98,00 → ratio 0,98 → pitch −2,00 %.
Hors de la plage (±8 % par défaut), le deck ne bouge pas : un avertissement propose d'élargir la plage
ou d'utiliser ×2 / ×½.

Le BPM saisi donne le **tempo, jamais la phase** : le logiciel n'entend pas le DJ précédent. La phase se cale
à l'oreille avec le flash des temps, le TAP et le nudge. Une erreur de x BPM décale la phase de x temps par
minute, d'où l'ajustement fin à 0,01 BPM.

## Stems

- Séparation **hors du temps réel** (thread de fond, interface `ISeparator` remplaçable), en deux qualités :
  - maximale : voix par **BS-RoFormer** recodé en C++ (`Roformer.cpp` : lecture des poids PyTorch sans
    PyTorch, calcul matriciel par Accelerate sur macOS, BLAS sous Linux, calcul maison sous Windows) ;
  - rapide : voix par UVR-MDX-NET Voc FT + Kim Vocal 2 via ONNX Runtime (recouvrement, débruitage,
    minimum spectral) ;
  - puis batterie et basse (MDX-Net KUIELab) cherchées dans l'instrumental, et **kick / charleston**
    tirés de la batterie par NMF (`DrumSplitter`).
- Cache disque (Ogg 320 kbit/s) : voix, batterie, basse, kick, charleston ; Melody = original − le reste ;
  une version de cache par qualité. Préparation à l'avance en arrière-plan (les decks passent devant).
- Lecture : 6 parties (voix, melody, basse, reste de la batterie, kick, charleston) avec gains lissés ;
  le morceau d'origine est lu tel quel quand tout est à 1.
- **Voix à part** : quand un effet vise VOCAL ou INSTRU, le deck sort deux bus (instrumental, voix) ;
  avec le Key Lock, un Stretch à 4 canaux prend le relais en fondu (≈ 21 ms, gain selon la corrélation).
- Un seul état par deck (niveau, Mute, Solo, kick, charleston) partagé par les pads, les sliders et le MIDI.
- Le morceau joue normalement tant que les stems ne sont pas prêts.

## Interface

- Thème DOC original : fond très sombre, Deck A bleu, Deck B rose-rouge.
- Disposition (version 1.1, proche de VirtualDJ) : waveforms en haut, decks de chaque côté du mixer,
  zone de pads sous chaque deck (`PerformancePanel` : 4 onglets × 8 pads, voyants, mode DÉPLACER),
  effets sous le mixer, explorateur + bibliothèque en bas, et à droite une colonne à onglets
  (`SidePanel` : banque de samples, Stems Mixer, BPM / horloge).
- Banque de samples (`SampleLibrary`, thread de l'interface) : banques gardées dans les réglages, sons copiés
  dans le dossier « Samples », 16 emplacements du moteur (8 par deck), étirement au tempo en arrière-plan.
- Raccourcis clavier (`KeyboardShortcuts`) et réglages de la séance gardés par `MainComponent`.
- Jog : fonctionnement et lisibilité inspirés de Serato, dessin original (anneau de progression, alerte de fin,
  repère qui tourne à 33⅓ tours/min, hot cues sur l'anneau).
- La disposition est calculée par une fonction pure (`computeMainLayout`) vérifiée par les tests.

## Plateformes

| | macOS | Windows |
| --- | --- | --- |
| Version minimale | macOS 12 | Windows 10 (1607) |
| Processeurs | Apple Silicon + Intel (binaire universel) | 64 bits |
| Pilotes audio | CoreAudio | WASAPI, ASIO en option |
| Compilation | Xcode | Visual Studio 2022 ou plus |

Dans `DeckEngine` (étape 5) : `DeckPlayer`, la lecture d'un deck dans le thread audio (interpolation
cubique, CUE, fondus). Dans `AudioEngine` : `TrackHandOff` remet les morceaux au thread audio et ne les
libère qu'une fois lâchés.

Dans `Mixer` (étapes 6-7) : `MixerParameters` (réglages atomiques écrits par l'interface ou le MIDI,
et correspondances des boutons), `ChannelStrip` (gain, EQ isolateur Linkwitz-Riley, filtre à variables
d'état) et `Mixer` (volumes, crossfader, Master, protection, bus CUE et casque).

Étapes 8 à 11 :

- `BPMEngine/BpmMath` : calculs de tempo (ratio, pitch, ×2 / ×½ pour le SYNC) et `TapTempo`.
- `MasterClock` : l'horloge Master (Interne, Deck A, Deck B, Externe). Une source deck à l'arrêt
  continue sur sa lancée (même tempo, même phase). La phase publiée correspond à la fin du bloc,
  comme la position des decks.
- `DeckEngine/DeckControls` : réglages continus d'un deck (pitch, plage, bend, Key Lock, SYNC,
  quantize, jog, niveaux des stems), atomiques, écrits par l'interface ou le MIDI.
- `DeckPlayer` : tempo, Key Lock (Signalsmith Stretch, avec `outputSeek` pour que le son
  corresponde à la position, et un premier passage dans `prepare()` qui réserve toute la mémoire),
  jog (la main déplace une cible que le disque suit en 12 ms ; sans la main, un tour décale
  la phase de 0,18 s), hot cues, boucles (sans Key Lock : fondu enchaîné de 4 ms au retour ;
  avec Key Lock : le Stretch lit en continu dans la boucle), grille et quantize.
- `AudioRenderer` : au début de chaque bloc, l'horloge calcule tempo et phase, puis chaque deck
  en SYNC prend son tempo et corrige sa phase (saut au moment du SYNC ou du PLAY, puis correction
  de ±2 % au plus). Plusieurs écrivains (interface, MIDI) peuvent poster des commandes : ils passent
  l'un après l'autre, le thread audio ne prend jamais ce verrou.
- `DeckManager/Waveform` : crêtes des graves, médiums et aigus par tranche de 128 échantillons,
  calculées au chargement. `UserInterface` : `ScrollingWaveform`, `TrackOverview`, `JogWheel`,
  `BpmPanel`, `DeckComponent`.

Étapes 12 et 13 :

- `MusicLibrary/MusicLibrary` : base SQLite (`library.db` dans le dossier de l'application ; SQLite du système
  sous macOS, `winsqlite3` de Windows), tables `tracks`, `playlists`, `playlist_tracks`, `history`.
  Thread-safe (un verrou), jamais appelée depuis le thread audio.
- `MusicLibrary/TagReader` (TagLib 2, LGPL/MPL, statique), `MusicLibrary/LibraryScanner` (import en arrière-plan,
  par paquets de 100 dans une transaction).
- `TrackAnalyzer/TrackAnalyzer` : flux spectral (graves renforcés), tempo par repliement des attaques sur
  20 s puis sur tout le morceau, phase, tonalité (chromagramme + profils de Krumhansl) ;
  `TrackAnalyzer/AnalysisService` : file d'analyse, un morceau à la fois, priorité basse.
- `App/LibraryDeckLink` : relie decks, bibliothèque et analyse (remet grille et hot cues quand le thread
  audio a le morceau, enregistre les changements, historique).
- `UserInterface/AppServices` : ce que l'application prête à l'interface. `UserInterface/LibraryComponent`.

Étapes 14 à 16 :

- `StemsEngine/StemSeparator` : `ISeparator` (remplaçable) et `MdxSeparator` : 3 modèles MDX-Net
  (KUIELab, Music Demixing Challenge 2021 ; paramètres d'Ultimate Vocal Remover : FFT 6144 / 4096 / 16384,
  2048 cases, 512 trames, saut 1024, compensation 1,035), STFT avec pocketfft, tranches de 11,6 s.
  ONNX Runtime n'est pas lié : il est copié à côté de l'application et ouvert au premier usage
  (`ORT_API_MANUAL_INIT`) ; s'il manque, seul le bouton PRÉPARER échoue, avec un message.
  Un seul modèle en mémoire à la fois.
- `StemsEngine/StemsService` : file de travail (un morceau à la fois, priorité basse), téléchargement
  et vérification des modèles, cache Ogg Vorbis (`Stems/<empreinte du fichier>/`), Melody calculée
  au chargement. Le cache est en Ogg plutôt qu'en FLAC pour la place (≈ 15 Mo par morceau au lieu
  de ≈ 100) : comme Melody est le reste, la somme des 4 stems reste exacte.
- `AudioEngine/TrackHandOff` : `StemsHandOff`, même principe que pour les morceaux.
- `DeckPlayer` : lit les 4 stems avec leurs gains lissés (30 ms), ou le morceau d'origine quand
  tout est à 100 %. `App/StemsDeckLink`, `UserInterface/StemsPanel`.

Étapes 17 et 17 bis :

- `EffectsEngine/BeatFx` : une unité d'effets (6 effets), lignes à retard de 10 s préparées à l'avance,
  dosage lissé (20 ms), traîne de 4 s qui s'efface sur la dernière demi-seconde. Placée entre le deck
  (avec ses stems) et la voie du mixer.
- `EffectsEngine/SamplerBank` : 8 emplacements, lecture avec fondus de 3 ms, sons de départ fabriqués
  par le calcul (aucun fichier). Le sampler entre dans le Master avant le volume et la protection.
- `AudioEngine/TrackHandOff` : `ObjectHandOff<T>` remet stems et sons du sampler au thread audio
  avec une numérotation commune, et ne les libère qu'une fois lâchés.

Étapes 18 et 19 :

- `MIDIManager/MidiMapping` : catalogue des commandes pilotables (« deck1.play »…), liens message → commande,
  XML, préréglage DDJ-FLX10 (liste officielle E1 : deck n sur le canal n, pads sur 8/10, mixer, BEAT FX sur 5,
  navigateur sur 7). Les commandes 14 bits reconnaissent aussi l'octet de poids faible (CC + 32).
- `MIDIManager/MidiManager` : entrées et sorties MIDI, MIDI Learn, LED. Sur le thread MIDI, les réglages
  continus (faders, boutons rotatifs, jog) vont tout de suite dans les valeurs atomiques ; les appuis passent
  au thread de l'interface (AsyncUpdater). `UserInterface/MidiComponent` : la fenêtre MIDI.
