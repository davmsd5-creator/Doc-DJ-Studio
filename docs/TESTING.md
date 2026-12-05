# Tests

## Tests automatiques

Ils tournent sans fenêtre ni carte son, à chaque compilation sur GitHub Actions (macOS et Windows).

```sh
ctest --preset macos      # sur Mac
ctest --preset windows    # sur PC
```

Contenu au Jalon 1 :

- constantes du moteur (4 decks maximum, 2 actifs au départ) ;
- informations de version et de système ;
- textes accentués (UTF-8) ;
- disposition de l'écran : aucune zone vide, aucun chevauchement, toute la fenêtre utilisée,
  pour cinq tailles de fenêtre de 1093 x 614 à 2560 x 1440.

## Test manuel du Jalon 1

À faire sur macOS **et** sur Windows, avec les applications téléchargées depuis GitHub Actions.

1. L'application s'ouvre et affiche « DOC DJ STUDIO » dans la barre de titre.
2. Les zones de la maquette sont présentes : waveforms, Deck A (bleu), mixer, Deck B (rose-rouge),
   bibliothèque, BPM manuel, Stems Mixer, effets, sampler.
3. Chaque zone affiche « À venir » avec son étape ; aucun bouton ne fait semblant de marcher.
4. L'horloge en haut à droite avance chaque seconde.
5. Le survol des onglets grisés affiche l'étape où ils arriveront.
6. « À propos » ouvre une fenêtre avec la version, la licence et le lien GitHub ; « Fermer » la ferme.
7. La fenêtre s'agrandit et se réduit jusqu'à sa taille minimale sans chevauchement.
8. La barre d'état affiche la version, le système et le processeur.
