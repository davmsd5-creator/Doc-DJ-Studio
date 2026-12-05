# 0001 - C++20, JUCE 9 et CMake

- **Date** : 5 décembre 2026
- **État** : accepté

## Contexte

DOC DJ STUDIO doit fonctionner sur Windows et macOS, avec un moteur audio temps réel, du MIDI et une interface
personnalisée. Le développeur travaille sur Mac ; les versions Windows doivent pouvoir être compilées sans
installer Visual Studio en local.

## Décision

- Langage **C++20**.
- Framework **JUCE 9** (version 9.0.6, figée par tag), pour l'audio, le MIDI, les pilotes et l'interface.
- **CMake** 3.22 ou plus, avec des presets pour macOS, Windows et le développement rapide.
- Dépendances téléchargées automatiquement par CMake (FetchContent), à des versions figées.
- **GitHub Actions** compile et teste macOS (binaire universel) et Windows à chaque envoi de code.
- Code partagé entre l'application et les tests via une bibliothèque CMake INTERFACE, pour que chaque
  exécutable compile les modules JUCE une seule fois.
- Runtime C++ intégré à l'exécutable Windows, pour éviter l'installation du « Visual C++ Redistributable ».

## Conséquences

- Aucun outil payant n'est nécessaire.
- La version Windows est disponible même sans PC de développement.
- macOS 12 est la version minimale (exigence de JUCE 9 et des Xcode récents).
