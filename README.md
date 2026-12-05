# DOC DJ STUDIO

Logiciel DJ personnel pour Windows et macOS, développé par DOC ART avec Claude.

[![Compilation](https://github.com/davmsd5-creator/Doc-DJ-Studio/actions/workflows/build.yml/badge.svg)](https://github.com/davmsd5-creator/Doc-DJ-Studio/actions/workflows/build.yml)

> **État : étape 4 (en validation).** L'application ouvre la sortie audio et charge un morceau sur chacun
> des deux decks ; la lecture arrive à l'étape 5 de la [feuille de route](docs/ROADMAP.md). Rien n'est
> simulé : chaque zone pas encore développée affiche « À venir ».

## Télécharger

- **Dernière compilation** : onglet [Actions](https://github.com/davmsd5-creator/Doc-DJ-Studio/actions) →
  dernier passage vert de « Compilation » → section **Artifacts** (il faut être connecté à GitHub).
- **Versions validées** : onglet [Releases](https://github.com/davmsd5-creator/Doc-DJ-Studio/releases), à partir de v0.1.0.

### Premier lancement

- **macOS** : l'application n'est pas notarisée par Apple. Double-clique dessus une fois, puis va dans
  Réglages Système > Confidentialité et sécurité > **Ouvrir quand même**.
- **Windows** : si SmartScreen s'affiche, clique sur **Informations complémentaires**, puis **Exécuter quand même**.

## Ce qui fonctionne

- Fenêtre redimensionnable, thème sombre DOC (Deck A bleu, Deck B rose-rouge).
- Disposition de la maquette : waveforms, Deck A, mixer, Deck B, bibliothèque, BPM manuel, Stems Mixer,
  effets, sampler. Chaque zone indique l'étape où elle deviendra fonctionnelle.
- Horloge et fenêtre « À propos » avec le lien vers ce code source.
- **Sortie audio** (étape 3) : ouverte au lancement, choisie dans **Settings** (pilote, sortie, canaux,
  fréquence, tampon) et gardée d'un lancement à l'autre.
- **Son de test** (étape 3) : un « la » à −18 dBFS pour vérifier que le son sort bien.
- **Decks A et B** (étape 4) : chargement d'un morceau par bouton ou glisser-déposer, décodé en mémoire en
  arrière-plan ; MP3, WAV, AIFF, FLAC, OGG, Opus (et M4A sur Mac). Pas encore de lecture.
- **Barre d'état** : version, système, et l'état réel de la sortie audio (fréquence, tampon, latence,
  charge, décrochages).

Les réglages sont enregistrés dans `~/Library/Application Support/DOC DJ STUDIO/` (macOS) ou
`%APPDATA%\DOC DJ STUDIO\` (Windows).

## Compiler soi-même

Prérequis : [CMake](https://cmake.org) 3.22 ou plus, plus **Xcode** (macOS) ou **Visual Studio 2022 ou plus**
avec « Développement Desktop en C++ » (Windows). JUCE 9 et Catch2 sont téléchargés automatiquement.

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
