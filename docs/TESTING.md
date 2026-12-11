# Tests

## Tests automatiques

Ils tournent sans fenêtre ni carte son, à chaque compilation sur GitHub Actions (macOS et Windows).

```sh
ctest --preset macos      # sur Mac
ctest --preset windows    # sur PC
```

Depuis le Jalon 1 :

- constantes du moteur (4 decks maximum, 2 actifs au départ) ;
- informations de version et de système ;
- textes accentués (UTF-8) ;
- disposition de l'écran : aucune zone vide, aucun chevauchement, toute la fenêtre utilisée,
  pour cinq tailles de fenêtre de 1093 x 614 à 2560 x 1440.

Depuis l'étape 3 (le son est calculé hors ligne et vérifié échantillon par échantillon) :

- file de commandes sans verrou : ordre gardé, refus propre quand elle est pleine, 200 000 commandes
  entre un écrivain et un lecteur qui tournent en même temps ;
- son de test à 44,1, 48 et 96 kHz : départ à zéro, niveau −18 dBFS, fréquence 440 Hz, silence exact
  après l'arrêt, aucun saut plus grand qu'une sinusoïde normale (pas de clic) ;
- même son quelle que soit la taille des blocs (de 1 à 12 000 échantillons) ;
- rendu audio : sorties remises à zéro, son de test sur les canaux Master seulement, reprise avec fondu
  après un redémarrage de la sortie, canal absent toléré ;
- **aucune allocation mémoire** pendant 2 000 blocs de rendu (le programme de tests compte chaque
  allocation ; on a vérifié qu'il voit bien une allocation ajoutée exprès) ;
- textes de la barre d'état (kHz, ms avec virgule, pluriels) ;
- réglages audio enregistrés puis relus, emplacement du fichier ;
- traductions françaises des textes de JUCE.

Depuis l'étape 4 (decks) :

- décodage à l'identique, échantillon par échantillon, de fichiers WAV 16 et 24 bits, WAV 32 bits
  flottants, AIFF et FLAC, écrits par les tests, sur plusieurs blocs de décodage ;
- MP3 de test (1 s de « la ») : durée, niveau de chaque canal, fréquence, ordre gauche/droite ;
- fichier mono copié sur les deux canaux ;
- erreurs : fichier introuvable, texte déguisé en MP3, extension inconnue, fichier sans son,
  morceau trop long ;
- annulation et avancement du décodage ;
- decks : chargement en arrière-plan, échec avec message, nouveau chargement qui remplace l'ancien,
  éjection pendant le chargement, fermeture pendant un chargement sans plantage.

Depuis l'étape 5 (lecture) :

- lecture à l'identique quand le morceau et la carte son ont la même fréquence ;
- note conservée d'un morceau à 44,1 kHz sur une carte à 48 kHz ;
- pause et reprise au même endroit, sans clic ; sauts en pleine lecture en fondu enchaîné ;
- CUE façon CDJ (écoute tant qu'on appuie, retour au point CUE, PLAY pendant l'écoute) ;
- arrêt en fin de morceau ; deck vide silencieux ;
- un morceau remplacé n'est libéré qu'après que le thread audio l'a lâché ;
- aucune allocation mémoire avec deux decks en lecture, sauts et CUE compris.

Depuis les étapes 6 et 7 (mixer et casque) :

- correspondances des boutons (EQ, volumes, crossfader, filtre, protection) ;
- une voie au neutre ne change pas le niveau (60 Hz, 1 kHz, 8 kHz) ;
- chaque bande de l'EQ se coupe (plus de 25 à 35 dB) sans toucher les autres ; +6 dB en montée ;
- filtre passe-bas et passe-haut (plus de 40 dB d'atténuation) ;
- volumes, crossfader, voie en THRU ; protection du Master (jamais au-dessus de 0 dBFS) ;
- casque : voie en CUE entendue même volume baissé, mélange vers le Master ;
- pas de clic quand un volume est coupé d'un coup ;
- aucune allocation dans le rendu complet (decks, mixer, casque).

## Test de bout en bout sous Linux (machine de développement)

La sortie ALSA de l'application est envoyée dans un fichier, puis analysée : niveau, fréquence,
silence avant et après, plus grand saut entre deux échantillons. Ce test vérifie toute la chaîne
(fenêtre Settings, bouton, file de commandes, thread audio, pilote), mais pas CoreAudio ni WASAPI :
le test à l'oreille sur Mac et sur PC reste nécessaire.

## Test manuel des étapes 6 et 7

1. Deux morceaux en lecture : le crossfader passe de l'un à l'autre ; au centre, les deux sont à fond.
2. Tourner HI, MID, LOW tout à gauche : la bande disparaît complètement ; tout à droite : +6 dB.
3. FILTER à gauche : le son devient sourd ; à droite : il ne reste que les aigus ; au centre : rien ne change.
4. Double-clic sur un bouton : retour au neutre.
5. Monter fort les deux decks : le voyant PROTECTION s'allume, le son ne sature pas en numérique.
6. Avec le DDJ-FLX10 : brancher le casque, appuyer sur CUE d'une voie : on l'entend au casque, pas dans
   les enceintes ; le bouton CUE/MST mélange avec le Master ; CASQUE règle le volume.

## Test manuel de l'étape 5

1. Charger un morceau, cliquer **PLAY** : le son sort, le temps avance, la barre se remplit.
2. **PLAY** à nouveau : pause, sans clic. Encore : reprise au même endroit.
3. En pause, appuyer sur **CUE** : le point CUE (repère orange) se pose ici ; maintenir CUE fait écouter,
   relâcher revient au point CUE.
4. En lecture, **CUE** revient au point CUE et met en pause.
5. Cliquer sur la barre de position : la lecture saute à cet endroit, sans clic.
6. Pendant la lecture, **Charger…** et **Éjecter** sont refusés avec un message.

## Test manuel de l'étape 4

1. Sur le Deck A, cliquer **Charger…** et choisir un MP3 : le titre (nom du fichier), la durée,
   « MP3 », la fréquence et « stéréo » s'affichent.
2. Glisser un fichier WAV ou FLAC depuis le Finder sur le Deck B : le cadre s'éclaire pendant le
   glisser, puis le morceau se charge.
3. Charger un long morceau (un mix d'une heure, par exemple) : la barre d'avancement monte, la
   fenêtre reste fluide, **Annuler** arrête le chargement. Au-delà d'environ 25 min à 44,1 kHz,
   un message explique que le morceau est trop long pour l'instant.
4. Charger un M4A (sur Mac) : il se charge.
5. **Éjecter** vide le deck.
6. Glisser un fichier qui n'est pas de la musique (un PDF) : le deck ne réagit pas.
7. Fermer l'application pendant un chargement : elle se ferme tout de suite, sans erreur.

## Test manuel de l'étape 3

À faire sur macOS (puis sur Windows dès que possible), avec l'application téléchargée depuis GitHub.

1. Au lancement, la barre du bas affiche à droite la sortie audio réelle (par exemple
   « Audio : Haut-parleurs MacBook Pro · 48 kHz · 512 éch. · … ») et un point bleu.
2. Le survol de ce texte affiche le détail : pilote, tampon en ms, latence, charge, décrochages.
3. **Settings** ouvre la fenêtre « Réglages audio ». Les libellés sont en français.
4. Baisser le volume, puis cliquer **Son de test** : un « la » continu et doux se fait entendre,
   sans clic au départ. Le bouton devient bleu (« Arrêter le son ») et la barre du bas indique
   « son de test en cours ».
5. **Arrêter le son** : le son s'arrête sans clic.
6. Relancer le son, puis fermer la fenêtre (bouton **Fermer**, croix ou touche Échap) : le son s'arrête.
   Pendant le son, changer la fréquence ou le tampon : le son s'arrête aussi, net (la sortie redémarre).
   Relancer le son puis quitter l'application : le son s'arrête avec un fondu, sans clic.
7. Changer le tampon (par exemple 256), fermer l'application, la rouvrir : la barre du bas affiche
   toujours 256.
8. Si le DDJ-FLX10 est branché : le choisir dans **Sortie**, lancer le son de test, il sort par
   la sortie Master du contrôleur.
9. Débrancher la sortie choisie pendant le son de test : l'application ne plante pas, le son de test
   s'arrête, et la barre du bas affiche la sortie de secours choisie par le système (ou « aucune sortie »).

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

## Étapes 8 à 11

- calculs de tempo : ratio, pitch, demi-tons, arrondi au 0,01 BPM, phase ramenée entre −½ et +½ temps ;
- SYNC : tempo exact, ×½ et ×2, refus hors de la plage, BPM inconnu ;
- TAP : moyenne des tapes, tape un peu en retard, remise à zéro après une pause ;
- Key Lock : 440 Hz joué à +10 % reste à 440 Hz (484 Hz sans Key Lock) ; avec et sans Key Lock,
  le son reste calé à moins de 3 ms à −6 %, 0 % et +6 % ;
- SYNC sur deux morceaux de clics (124 et 120 BPM) : tempo pris, phase calée à 1 % de temps près,
  tenue 10 s, suit le pitch du Master ; horloge externe : BPM saisi, PHASE et TAP suivis tout de suite ;
- hot cues (pose calée sur le temps, saut, effacement), boucles (auto, ½, sortie, saut de temps),
  boucle avec Key Lock, jog (main posée, scratch d'un dixième de tour = 0,18 s, reprise, nudge) ;
- waveform : chaque bande reçoit sa fréquence ;
- aucune allocation dans le rendu avec SYNC, Key Lock, boucles, hot cues et scratch en même temps.

## Étapes 12 et 13

- bibliothèque (base SQLite temporaire) : ajout de 3 morceaux, nouvel ajout qui met à jour sans doubler,
  recherche sur plusieurs mots, tri par BPM, analyse enregistrée, hot cues relus à l'identique,
  grille modifiée sans perdre la tonalité ; historique (3 lectures), playlist (ordre d'ajout, pas de doublon,
  renommer, retirer), retrait d'un morceau (il sort aussi des playlists et de l'historique) ;
- tags : titre et artiste d'un WAV écrit avec ses infos, nom du fichier sinon, durée ;
- import : 3 fichiers audio trouvés dans un dossier et un sous-dossier, le fichier texte ignoré ;
- analyse : 128, 100, 93,5, 120 et 174 BPM (174 peut sortir à 87, demi-tempo) au 0,02 près et 1er temps
  à moins de 15 ms ; motif avec basse en impulsions et charleston (124, 120, 98, 112 BPM) ;
  La mineur → 8A · Am, Ré majeur → 10B · D ; morceau trop court ou analyse annulée : pas de résultat.
- vérifié dans l'application (Linux, sans carte son) : deux morceaux chargés au lancement entrent dans la
  bibliothèque, analysés à 124,00 et 120,00 BPM, 8A · Am et 6A · Gm.

## Étapes 14 à 16

- STFT puis STFT inverse : identique au signal (écart < 0,0001) pour 4096, 6144 et 16384 points ;
- avec un modèle neutre, 30 s passées en tranches de 11,6 s ressortent à l'identique (× 1,035) :
  pas de trace aux jointures ;
- vraie séparation (Linux, à la main, avec `DOCDJ_MODELS_DIR`) sur un mélange de synthèse de 24 s :
  corrélation avec la vraie voix > 0,95, batterie > 0,9, basse > 0,8 (mesuré : 0,998 / 0,979 / 0,907
  dans le prototype Python qui a servi de référence) ;
- cache : séparation, fichiers écrits, relecture sans séparer, « Vider » ;
- Melody = le reste : la somme des 4 stems redonne le morceau à 0,000001 près ;
- deck avec stems : tous à 100 % = le morceau d'origine ; voix coupée = il ne reste que le reste ;
  aucune allocation dans le rendu.

## Étapes 17 et 17 bis

- chaque effet (ECHO, REVERB, FLANGER, PHASER, ROLL, CRUSH) change le son, sans valeur folle,
  puis, une fois éteint et sa traîne finie, laisse passer le son à l'identique ;
- écho d'un demi-temps à 120 BPM : la répétition tombe à 0,25 s (à 1 ms près) ;
- sampler : silence au départ, le son joue, un nouvel appui le relance, il s'arrête à la fin ;
  les 8 sons de départ existent ;
- aucune allocation dans le rendu (6 effets allumés puis éteints, sampler).

## Étapes 18 et 19

- préréglage DDJ-FLX10 : les messages de la liste officielle mènent aux bonnes commandes (PLAY, SYNC,
  pads de hot cue, fader de la voie 2, crossfader, BEAT FX, LOAD, octet de poids faible du tempo,
  jog) ; toutes ses commandes existent ; aller-retour en XML ;
- messages reçus : tempo 14 bits (bas = +100 %, milieu = 0), fader, crossfader, COLOR, jog (main posée,
  10 crans = 10/5760 de tour), SYNC, KEY SYNC, CUE casque, BEAT FX (ON, choix, voie, dosage), ACTIVE PART ;
- bibliothèque : BROWSE (+3 puis −1) et LOAD ;
- MIDI Learn : une note reliée à CUE du Deck B ; un fader 14 bits refuse une note et prend un CC.

## Étapes 20 et 21

- charge : 20 s de rendu avec 2 decks (Key Lock, stems, SYNC), 2 effets et le sampler, hot cues et sampler
  déclenchés en route : rendu au moins 3 fois plus rapide que le temps réel (mesuré ≈ 30 fois sous Linux) ;
- robustesse : 20 000 commandes et réglages au hasard, rendus par blocs de 160 à 480 échantillons :
  aucune valeur folle, jamais au-dessus de 0 dBFS, aucune allocation.

## Version 1.1

- voix à part : la somme des deux bus (instrumental + voix) redonne exactement le son du deck sans Key Lock ;
  avec Key Lock, passage en fondu sans clic et au même niveau (± 1,5 dB) ; le bus voix ne contient pas
  l'instrumental ; aucune allocation ;
- routage des effets : un écho sur VOCAL change la voix et pas l'instrumental, sur INSTRU l'inverse,
  sur ENSEMBLE les deux (mesuré fréquence par fréquence à la sortie Master) ;
- KICK et HI-HAT coupent leur partie de la batterie, le reste ne bouge pas ;
- sampler : 16 pads, départ dès le bloc suivant l'appui, volume par pad, synchro (un son à 120 BPM suivi
  à 132 BPM finit 10 % plus tôt), étirement sans changer la hauteur ;
- banque de samples : banques, import (copie du fichier), réglages relus au lancement suivant ;
- raccourcis : Q = CUE 1 du Deck A, une touche par action, gardés ;
- stems : kick et charleston d'une batterie connue (kick > 15 dB de SDR), somme des parties = le morceau,
  préparation à l'avance de fichiers ;
- séparation réelle (si les modèles sont installés : DOCDJ_MODELS_DIR) et **BS-RoFormer en C++ comparé
  au code de référence PyTorch** sur une tranche réelle (DOCDJ_ROFORMER_CKPT, DOCDJ_ROFORMER_REF) :
  accord de 64,7 dB ;
- la qualité de séparation elle-même est mesurée par le banc d'essai de tests/tools/stems-eval
  (résultats dans docs/STEMS.md) ;
- charge (machine de développement, 2 cœurs, tampon de 256) : ≈ 6 % d'un cœur en moyenne avec 2 decks
  en Key Lock, stems, SYNC, un effet sur la voix et un sur tout le deck ; un saut (hot cue) avec la voix
  à part coûte ≈ 60 à 85 % d'un bloc (deux fois la version 1.0, le Stretch traite 4 canaux).

Essais à faire par DOC ART sur son Mac : les quatre onglets de pads des deux decks, le déplacement des pads,
la saisie du BPM, la banque de samples (import, glisser-déposer, synchro), les effets sur VOCAL / INSTRU,
la séparation en qualité maximale sur de vrais morceaux (fuites, temps de calcul), le DDJ-FLX10.
