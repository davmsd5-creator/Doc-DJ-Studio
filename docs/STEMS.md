# Séparation des stems : banc d'essai et choix de la version 1.1

DOC DJ STUDIO 1.0 laissait entendre des instruments derrière la voix (VOCAL, ACAPELLA). Pour la
version 1.1, plusieurs modèles et méthodes ont été **mesurés** avant d'être retenus. Les scripts sont
dans `tests/tools/stems-eval`.

## Banc d'essai

Mélanges de 14 s fabriqués pour connaître la vérité (chaque partie est connue séparément) :

| Test | Contenu | Difficulté |
| --- | --- | --- |
| T1 | voix + batterie | batterie derrière la voix |
| T2 | voix + basse lourde + kick | basse très présente |
| T3 | voix + orchestre à cordes | mélodies dans la tessiture de la voix |
| T4 | voix + chœurs (deux autres voix décalées en hauteur) + morceau complet | chœurs |
| T5 | voix avec réverbération (2 s) + piano ragtime | réverbération |
| T6 | voix + morceau complet + batterie + basse + valse, voix 3 dB plus bas | instrumental dense |

Plus des pistes **à vide** : cinq instrumentaux réels sans voix (la voix séparée devrait être
muette : on mesure ce qui fuit) et une voix seule (l'instrumental séparé devrait être muet).

Voix : enregistrements réels (LibriSpeech, voix parlées : aucun jeu de voix chantées avec vérité
terrain n'était accessible ici). Instruments : morceaux réels (jeu d'exemples de librosa) ; batterie
et basse de synthèse pour avoir aussi leur vérité.

Mesures (museval, comme les concours de séparation) :

- **SDR** : qualité globale de la voix séparée (plus haut = mieux) ;
- **SIR** : instruments qui fuient dans la voix (plus haut = moins de fuites) ;
- **SAR** : artefacts du traitement (plus haut = voix plus naturelle) ;
- **fuite à vide** : niveau de la voix séparée sur un morceau sans voix (plus bas = mieux).

## Résultats : voix

Moyennes sur T1 à T6 (modèles MDX-Net, tranches recouvertes de moitié et débruitées) :

| Méthode | SDR | SIR | SAR | Fuite à vide (5 instrumentaux), dB |
| --- | --- | --- | --- | --- |
| Version 1.0 (KUIELab vocals, tranches collées) | 10,3 | — | — | −56,5 / −49,7 / −51,6 / −32,8 / −26,3 |
| UVR-MDX-NET Voc FT | 15,5 | 30,9 | 16,8 | −60 / −51 / −65 / −42 / −50 |
| Kim Vocal 2 | 15,6 | 30,4 | 16,9 | −60 / −51 / −64 / −31 / −49 |
| Voc FT + Kim Vocal 2 (moyenne) | 15,6 | 30,7 | 16,9 | −60 / −51 / −64 / −35 / −49 |
| **Voc FT et Kim Vocal 2, minimum spectral** (qualité rapide) | 15,5 | 30,9 | 16,8 | −62 / −53 / −66 / −42 / −51 |
| UVR-MDX-NET Inst HQ 4 (voix = mélange − instrumental) | 15,1 | 25,1 | 16,6 | −31 / −34 / −31 / −32 / −32 |
| Voc FT, Kim Vocal 2 et Inst HQ 4, minimum spectral | 15,2 | 31,0 | 16,5 | −63 / −60 / −68 / −50 / −57 |
| Masque de Wiener après Voc FT | 12,5 | 22,4 | 14,1 | −74 / −53 / −79 / −60 / −59 |

Comparaison avec **BS-RoFormer** (poids « viperx »), test par test (le calcul de référence PyTorch
prend plusieurs minutes par mélange : seuls les tests les plus difficiles ont été passés) :

| Test | Version 1.0 : SDR / SIR | Qualité rapide : SDR / SIR | **BS-RoFormer** : SDR / SIR |
| --- | --- | --- | --- |
| T3 voix + cordes | 2,5 / 22,2 | 15,2 / 27,6 | **16,6 / 31,5** |
| T6 instrumental dense | 4,2 / 22,2 | 12,4 / 24,7 | **14,6 / 30,5** |
| T4 voix + chœurs + morceau | 5,8 / 26,0 | 8,0 / 26,9 | **13,2 / 28,1** |

Fuites à vide (voix séparée sur un morceau **sans voix** ; plus bas = mieux) :

| Morceau sans voix | Version 1.0 | Qualité rapide | **BS-RoFormer** |
| --- | --- | --- | --- |
| valse (accordéon, mélodie chantante) | −26,3 dB | −50,5 dB | **−100,0 dB** (rien ne passe) |
| orchestre à cordes | −32,8 dB | −41,8 dB | **−58,8 dB** |

Le minimum spectral BS-RoFormer + Voc FT fait moins bien que BS-RoFormer seul (T3 : 15,7 / 30,3 ;
T6 : 13,0 / 27,9 ; T4 : 8,3 / 28,9) : il n'a pas été retenu.

**Choix :**

- **QUALITÉ MAXIMALE** (par défaut sur Mac) : voix par **BS-RoFormer** seul. Par rapport à la version 1.0,
  sur l'instrumental dense : +10,4 dB de SDR, +8,3 dB de SIR ; par rapport à la qualité rapide : 4 à 6 dB
  de fuites en moins.
- **QUALITÉ RAPIDE** : Voc FT et Kim Vocal 2 en minimum spectral (fuites les plus faibles des méthodes
  MDX-Net sans perte de SDR notable).
- Le masque de Wiener réduit les fuites sur les pistes à vide mais abîme la voix (SDR et SIR en baisse
  sur les vrais mélanges) : écarté.

## Résultats : batterie et basse

Modèles KUIELab passés sur le **mélange** (version 1.0) ou sur l'**instrumental** (mélange − voix,
version 1.1) :

| Test | Batterie, mélange → instrumental | Basse, mélange → instrumental |
| --- | --- | --- |
| T1 voix + batterie | SDR 17,4 → 18,8 dB ; voix dans la batterie −35,7 → −39,6 dB | — |
| T2 voix + basse lourde | SDR 9,2 → 10,0 dB ; voix −47,8 → −67,0 dB | SDR 21,6 → 21,6 dB |
| T6 dense | SDR 5,3 → 5,9 dB ; voix −28,2 → −33,0 dB | **SDR 4,6 → 11,2 dB ; voix −17,9 → −40,3 dB** |

## KICK et HI-HAT

Le modèle de batterie donne une seule piste. Le kick et le charleston en sont tirés par une
factorisation en matrices non négatives (NMF) contrainte par bandes, mesurée sur une batterie connue :

| Méthode | Kick (SDR) | Charleston (SDR) | Reste (SDR) |
| --- | --- | --- | --- |
| Filtres (kick < 150 Hz, charleston > 6 kHz) | 19,7 dB | −4,7 dB | 7,4 dB |
| **NMF retenue** (12 composantes, 80 itérations) | **25,0 dB** | **3,7 dB** | **9,2 dB** |

Le pad KICK coupe le kick proprement. Le pad HI-HAT coupe le charleston, mais une partie du souffle aigu
de la caisse claire part avec lui (et un peu de charleston reste) : c'est une limite de la méthode.

## Le BS-RoFormer dans DOC DJ STUDIO

- Les poids (640 Mo) sont téléchargés une fois depuis le dépôt public d'UVR et vérifiés.
- Le modèle est **recodé en C++** (lecture du fichier PyTorch sans PyTorch, 12 couches d'attention
  temps / fréquence, masque complexe). Sur une vraie tranche de 8 s, son résultat est identique à celui
  du code de référence PyTorch à **64,7 dB** près (test automatique, lancé à la main avec les poids).
- Calcul matriciel : **Accelerate** sur Mac (coprocesseur matriciel des puces Apple), un calcul maison
  multi-cœurs sous Windows (bien plus lent : la qualité rapide y reste le réglage par défaut).
- Coût : ≈ 9 téraflops par tranche de 8 s, tranches recouvertes de moitié. Sur la machine de
  développement (2 cœurs Linux, BLAS) : ≈ 3 minutes par tranche. Sur un Mac Apple Silicon récent, avec
  Accelerate, il faut compter plusieurs minutes par morceau : d'où le **cache** (une séparation par
  morceau, une fois pour toutes) et la **préparation à l'avance** depuis la bibliothèque (clic droit
  sur des morceaux → « Préparer les stems à l'avance »), en arrière-plan, sans gêner le mix.

## Limites (à vérifier sur de vrais morceaux)

- Le banc d'essai utilise des voix parlées : les voix chantées, plus riches, peuvent se comporter
  autrement. Les essais de DOC ART sur sa musique (afrobeat, kizomba) diront le reste.
- Même avec BS-RoFormer, la séparation n'est **pas parfaite** : dans les cas difficiles (chœurs mêlés à
  un morceau complet, instruments très proches de la voix), des restes d'instruments peuvent rester
  audibles, surtout en ACAPELLA à fort volume. Les mesures disent « nettement moins », pas « jamais ».
- Les chœurs sont rangés avec la voix (VOCAL et ACAPELLA les gardent).
- Charleston : séparation partielle (voir plus haut).
- Modèles non évalués ici : Mel-Band RoFormer de Kim et MDX23C (poids hébergés ailleurs que sur GitHub
  ou format non pris en charge), Demucs (poids hors GitHub). Ils pourront être ajoutés plus tard par la
  même interface.
