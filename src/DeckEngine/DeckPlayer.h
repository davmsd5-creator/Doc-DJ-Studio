// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "DeckManager/LoadedTrack.h"

namespace docdj
{
    /** La lecture d'un deck, dans le thread audio.

        - Lit le morceau en mémoire à n'importe quelle vitesse (interpolation cubique),
          ce qui sert aussi à passer de la fréquence du fichier à celle de la carte son.
        - Lecture / pause et CUE comme sur une platine CDJ.
        - Démarrages, arrêts et sauts sans clic : fondus de 4 ms, et fondu enchaîné
          entre l'ancienne et la nouvelle position quand on saute en pleine lecture.

        Toutes les méthodes s'appellent depuis le thread audio : aucune n'alloue de
        mémoire ni ne prend de verrou.
    */
    class DeckPlayer
    {
    public:
        static constexpr double declickSeconds = 0.004;

        /** Fréquence de la carte son. Garde le morceau, la position et la lecture en cours. */
        void prepare (double deviceSampleRate) noexcept;

        /** Nouveau morceau (ou nullptr) : arrêt, position et point CUE au début. */
        void setTrack (const LoadedTrack* newTrack) noexcept;

        void playPause() noexcept;
        void setPlaying (bool shouldPlay) noexcept;

        /** CUE enfoncé : en lecture, retour au point CUE et pause. À l'arrêt, pose le point CUE
            ici (si on a bougé) et joue tant que le bouton reste enfoncé. */
        void cueDown() noexcept;

        /** CUE relâché : fin de l'écoute, retour au point CUE (sauf si PLAY a été pressé entre-temps). */
        void cueUp() noexcept;

        /** Va à une position (en échantillons du morceau), sans clic si le deck joue. */
        void seek (double positionInTrackSamples) noexcept;

        /** Vitesse de lecture : 1 = vitesse normale (le pitch s'en servira). */
        void setTempoRatio (double ratio) noexcept;

        /** Écrit le son du deck (stéréo) dans left et right. */
        void render (float* left, float* right, int numSamples) noexcept;

        const LoadedTrack* getTrack() const noexcept { return track; }
        bool isPlaying() const noexcept              { return playing || previewing; }
        double getPosition() const noexcept          { return position; }
        double getCuePoint() const noexcept          { return cuePoint; }

    private:
        void readFrame (double where, float& left, float& right) const noexcept;
        void jumpTo (double newPosition) noexcept;
        void updateTargetGain() noexcept;
        void updateIncrement() noexcept;

        // Le morceau n'est lu que dans render() et les commandes : jamais dans prepare(),
        // qui peut être appelé avant que le thread audio ait reçu un nouveau morceau.
        const LoadedTrack* track = nullptr;
        double trackRate = 48000.0;
        double trackLength = 0.0;        // en échantillons du morceau
        double deviceRate = 48000.0;
        double tempoRatio = 1.0;
        double increment = 1.0;          // échantillons du morceau par échantillon de sortie

        double position = 0.0;           // tête de lecture principale
        double cuePoint = 0.0;
        bool playing = false;
        bool previewing = false;         // CUE tenu à l'arrêt

        float gain = 0.0f, targetGain = 0.0f, gainStep = 1.0f;

        // Ancienne position qui s'éteint pendant un saut en pleine lecture.
        double fadePosition = 0.0;
        float fadeGain = 0.0f;
    };
}
