# Règles du thread audio

Le thread audio doit rendre chaque bloc de son à temps, sinon on entend un clic ou une coupure.
Ces règles s'appliquent à tout code appelé depuis le callback audio, à partir de l'étape 3.

## Interdit dans le thread audio

- Allouer ou libérer de la mémoire (`new`, `delete`, `std::vector::push_back`, création de `juce::String`…).
- Lire ou écrire sur le disque, ou sur le réseau.
- Prendre un verrou qui peut bloquer (`std::mutex`, `juce::CriticalSection`…).
- Lancer un calcul lourd ou d'IA (analyse, séparation des stems).
- Écrire dans un journal, afficher un message, attendre un autre thread.

## Obligatoire

- Tout est préparé et alloué à l'avance, avec des tailles maximales connues (4 decks, taille de bloc maximale).
- Les commandes de l'interface et du MIDI arrivent par une file sans verrou.
- Les réglages continus (faders, boutons) sont des valeurs atomiques, lissées sur quelques millisecondes.
- Un morceau chargé est passé au deck d'un seul coup ; l'ancien est libéré sur un autre thread.
- Le callback active `juce::ScopedNoDenormals` (pas de pics de calcul dans les filtres et réverbes).
- Son en 32 bits flottants ; position de lecture et horloge en 64 bits.

## Vérifications

- Le nombre de décrochages audio est affiché dans la barre d'état, quand le pilote le fournit (étape 3).
- Les tests automatiques comptent les allocations mémoire pendant le rendu audio : il doit y en avoir
  zéro (étape 3). À étendre à chaque nouvelle source de son (decks, effets, stems).
- À venir : un détecteur d'allocation dans l'application elle-même en mode Debug (étape 20).
- Test d'endurance avant chaque version, dès qu'il y aura des decks : 1 h avec 2 decks, effets et stems,
  zéro décrochage à 256 échantillons.
