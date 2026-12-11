# DOC DJ STUDIO

Logiciel DJ personnel pour Windows et macOS, développé par DOC ART avec Claude.

[![Compilation](https://github.com/davmsd5-creator/Doc-DJ-Studio/actions/workflows/build.yml/badge.svg)](https://github.com/davmsd5-creator/Doc-DJ-Studio/actions/workflows/build.yml)

> **État : version 1.1 (feuille de route V1.1 : pads de performance, stems de haute qualité, sampler,
> routage des effets), développée et testée automatiquement.** Les essais sur le Mac de DOC ART et avec
> son DDJ-FLX10 restent à faire : les corrections viendront de ces essais.

## Télécharger

- **Dernière compilation** : onglet [Actions](https://github.com/davmsd5-creator/Doc-DJ-Studio/actions) →
  dernier passage vert de « Compilation » → section **Artifacts** (il faut être connecté à GitHub).
- **Versions validées** : onglet [Releases](https://github.com/davmsd5-creator/Doc-DJ-Studio/releases), à partir de v0.1.0.

### Premier lancement

- **macOS** : l'application n'est pas notarisée par Apple. Double-clique dessus une fois, puis va dans
  Réglages Système > Confidentialité et sécurité > **Ouvrir quand même**.
- **Windows** : si SmartScreen s'affiche, clique sur **Informations complémentaires**, puis **Exécuter quand même**.

## Ce qui fonctionne

- **Decks A et B** : chargement (bouton, glisser-déposer, double-clic dans la bibliothèque), PLAY/PAUSE,
  CUE façon CDJ, jog inspiré de Serato (scratch, nudge), **BPM modifiable au clavier près du jog**,
  pitch (±6 à ±50 %), boucles, saut de temps, quantize, waveforms 3 bandes qui défilent et vue du morceau entier.
- **Pads de performance** (sous chaque deck, 4 onglets de 8 pads avec voyants, déplaçables) :
  **HOT CUES** (8), **STEMS** (VOCAL, MELODY, BASS, ACAPELLA, KICK, HI-HAT, FX, INSTRUMENTAL),
  **STEMS+FX** (8 pads réglables), **SAMPLER** (banque choisie par le deck, synchro A / B / Master).
- **Tempo** : BPM du morceau (analyse ou saisie au 0,01), horloge Master (Interne, Deck A, Deck B, Externe),
  TAP, SYNC avec la phase (×2 / ×½), **Key Lock**.
- **Mixer** : gain, EQ 3 bandes isolateur, filtre, volumes, crossfader (2 courbes), Master protégé,
  préécoute au casque sur les sorties 3-4 (DDJ-FLX10).
- **Bibliothèque** : import de dossiers, tags, recherche, tri, historique, playlists, analyse automatique
  (BPM, grille, tonalité Camelot), hot cues et grille gardés.
- **Stems** : Vocals / Melody / Bass / Drums, plus Kick et Hi-hat. Qualité maximale (BS-RoFormer pour la
  voix) ou rapide (MDX-Net), mesurées dans [docs/STEMS.md](docs/STEMS.md) ; cache ; préparation à l'avance
  depuis la bibliothèque ; STEMS MIXER.
- **Effets** : 2 unités (ECHO, REVERB, FLANGER, PHASER, ROLL, CRUSH) calées sur le BPM, sur la voix,
  l'instrumental ou tout le deck ; 4 effets de pads par deck.
- **Sampler** : banques de 8 sons (les vôtres ou ceux de départ), volume et couleur par pad, départ immédiat,
  étirement au tempo du Deck A, du Deck B ou du Master.
- **Explorateur** : bibliothèque et dossiers du Mac ; **raccourcis clavier** (Q = CUE 1 du Deck A).
- **MIDI** : MIDI Learn et préréglage **Pioneer DDJ-FLX10** (avec les LED).

## Premiers pas

1. **Settings** : choisissez la sortie audio (le DDJ-FLX10 si vous l'utilisez) ; le casque passe tout seul
   sur les sorties 3-4.
2. **Bibliothèque** → **Importer…** : choisissez votre dossier de musique. L'analyse (BPM, grille, tonalité)
   se fait ensuite en arrière-plan.
3. Double-cliquez sur un morceau (ou glissez-le sur un deck), puis PLAY.
4. Pour caler deux morceaux : **MASTER** sur le deck de référence, **SYNC** sur l'autre.
5. Pour enchaîner après un autre DJ : panneau **BPM MANUEL**, tapez **TAP** sur ses temps (ou saisissez
   son BPM), puis **SYNC** ; calez la phase à l'oreille avec **PHASE ◀ ▶**.
6. **Stems** : **PRÉPARER** dans le STEMS MIXER (la première fois, les modèles se téléchargent, ≈ 90 Mo).
7. **DDJ-FLX10** : branchez-le, il est reconnu tout seul (bouton **MIDI** pour vérifier ou changer un lien).

Les réglages sont enregistrés dans `~/Library/Application Support/DOC DJ STUDIO/` (macOS) ou
`%APPDATA%\DOC DJ STUDIO\` (Windows).

## Compiler soi-même

Prérequis : [CMake](https://cmake.org) 3.24 ou plus, plus **Xcode** (macOS) ou **Visual Studio 2022 ou plus**
avec « Développement Desktop en C++ » (Windows). JUCE 9, Catch2, Signalsmith Stretch, TagLib, pocketfft et
ONNX Runtime sont téléchargés automatiquement (sous Linux, il faut en plus SQLite : `libsqlite3-dev`).

macOS (Terminal) :

```sh
cmake --preset macos
cmake --build --preset macos
ctest --preset macos
```

Windows (Developer PowerShell) :

```powershell
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
```

L'application se trouve ensuite dans `build/<preset>/DocDJStudio_artefacts/Release/`.

## Organisation du code

| Dossier | Contenu |
| --- | --- |
| `src/` | Un dossier par module : `App`, `Core`, `AudioEngine`, `DeckManager`, `Settings`, `UserInterface`… (voir [l'architecture](docs/ARCHITECTURE.md)) |
| `tests/` | Tests automatiques (Catch2), lancés à chaque compilation par GitHub Actions |
| `docs/` | Architecture, feuille de route, règles temps réel, fiches de décision |
| `cmake/` | Réglages de compilation et dépendances (versions figées) |

## Règles du projet

- Développement étape par étape : chaque étape est compilée, testée et validée avant la suivante.
- Aucune fonction seulement visuelle : une commande affichée doit vraiment marcher.
- Aucune fonction validée n'est supprimée sans raison ni sans prévenir.
- La stabilité audio passe avant l'ajout de fonctions ([règles temps réel](docs/REALTIME_RULES.md)).

## Licence

DOC DJ STUDIO est un logiciel libre sous licence **GNU AGPL v3 ou ultérieure** (voir [LICENSE](LICENSE)).
Il est construit avec [JUCE](https://juce.com), utilisé sous licence AGPLv3
(voir [licences tierces](docs/THIRD_PARTY_LICENSES.md)).

Le design s'inspire du fonctionnement de VirtualDJ, Serato DJ et rekordbox, mais aucun code, logo ni graphisme
de ces logiciels n'est utilisé. Ces noms appartiennent à leurs propriétaires respectifs.
