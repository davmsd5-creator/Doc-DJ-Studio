# Fichiers audio de test

| Fichier | Contenu | Fabrication |
| --- | --- | --- |
| `sine-440hz-1s.mp3` | 1 s de « la » à 440 Hz, 44,1 kHz, stéréo, 128 kb/s : gauche à 0,5 (−6 dBFS), droite à 0,25 (−12 dBFS) | `ffmpeg -f lavfi -i "aevalsrc=0.5*sin(2*PI*440*t)\|0.25*sin(2*PI*440*t):s=44100:d=1" -c:a libmp3lame -b:a 128k -ac 2 -map_metadata -1 -id3v2_version 0 -write_id3v1 0 sine-440hz-1s.mp3` |

Ces fichiers ont été fabriqués pour les tests : ils ne contiennent aucune œuvre protégée.
Les fichiers WAV, AIFF et FLAC des tests sont écrits à la volée par les tests eux-mêmes.
