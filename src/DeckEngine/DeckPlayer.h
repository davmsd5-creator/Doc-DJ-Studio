// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <vector>
#include <memory>

#include "DeckManager/LoadedTrack.h"

namespace docdj
{
    struct StemSet;

    /** La lecture d'un deck, dans le thread audio.

        - Lit le morceau en mémoire à n'importe quelle vitesse (interpolation cubique),
          ce qui sert aussi à passer de la fréquence du fichier à celle de la carte son.
        - Lecture / pause et CUE comme sur une platine CDJ ; hot cues, boucles, saut de temps.
        - Tempo, Key Lock (tempo changé sans changer la tonalité), jog (scratch et nudge).
        - Démarrages, arrêts et sauts sans clic : fondus de 4 ms, et fondu enchaîné
          entre l'ancienne et la nouvelle position quand on saute en pleine lecture.

        prepare() alloue (à appeler quand le thread audio ne tourne pas). Les autres méthodes
        s'appellent depuis le thread audio : aucune n'alloue de mémoire ni ne prend de verrou.
    */
    class DeckPlayer
    {
    public:
        static constexpr double declickSeconds = 0.004;
        static constexpr int numHotCues = 8;
        static constexpr int numStems = 4;
        /** Parties lues dans les stems : Vocals, Melody, Bass, reste de la batterie, Kick, Hi-hat. */
        static constexpr int numParts = 6;
        /** Un tour de jog = 1,8 s de musique, comme un vinyle à 33⅓ tours/min. */
        static constexpr double secondsPerTurn = 1.8;

        DeckPlayer();
        ~DeckPlayer();

        /** Fréquence de la carte son. Garde le morceau, la position et la lecture en cours. */
        void prepare (double deviceSampleRate);

        /** Nouveau morceau (ou nullptr) : arrêt, position, point CUE, hot cues et boucle remis à zéro. */
        void setTrack (const LoadedTrack* newTrack) noexcept;

        /** Stems du morceau (ou nullptr) : 4 pistes Vocals, Melody, Bass, Drums. */
        void setStems (const StemSet* stems) noexcept;
        /** Gains des 4 stems (lissés). Tous à 1 : le morceau d'origine est lu tel quel. */
        void setStemGains (const std::array<float, numStems>& gains) noexcept;
        /** Gains des 6 parties (Vocals, Melody, Bass, reste de la batterie, Kick, Hi-hat), lissés. */
        void setPartGains (const std::array<float, numParts>& gains) noexcept { partGains = gains; }
        /** Voix à part : le deck sort deux bus (instrumental et voix) pour les effets routés sur
            VOCAL ou INSTRU. Avec le Key Lock, le passage d'un mode à l'autre se fait en fondu. */
        void setSplitVocals (bool shouldSplit) noexcept { splitWanted = shouldSplit; }
        /** Le dernier rendu a sorti la voix à part. */
        bool isSplit() const noexcept { return split; }

        void playPause() noexcept;
        void setPlaying (bool shouldPlay) noexcept;

        /** CUE enfoncé : en lecture, retour au point CUE et pause. À l'arrêt, pose le point CUE
            ici (si on a bougé) et joue tant que le bouton reste enfoncé. */
        void cueDown() noexcept;
        /** CUE relâché : fin de l'écoute, retour au point CUE (sauf si PLAY a été pressé entre-temps). */
        void cueUp() noexcept;

        /** Va à une position (en échantillons du morceau), sans clic si le deck joue. */
        void seek (double positionInTrackSamples) noexcept;

        /** Vitesse de lecture : 1 = vitesse normale. */
        void setTempoRatio (double ratio) noexcept;
        double getTempoRatio() const noexcept { return tempoRatio; }

        /** Key Lock : le tempo change, la tonalité reste. */
        void setKeyLock (bool shouldLock) noexcept;
        bool isKeyLockOn() const noexcept { return keyLockWanted; }

        /** Jog : main posée (scratch) ou non (nudge), et tours de jog. */
        void setJogTouched (bool touched) noexcept;
        void moveJog (double turns) noexcept;
        bool isScratching() const noexcept { return scratching; }

        /** Rattrape doucement un décalage de phase (en échantillons du morceau). */
        void nudgeBy (double trackSamples) noexcept { nudgeRemaining += trackSamples; }

        /** Grille des temps : BPM d'origine (0 = inconnu) et position d'un temps (échantillons). */
        void setBeatgrid (double nativeBpm, double firstBeatSamples) noexcept;
        /** Pose un temps de la grille à la position actuelle (le BPM ne change pas). */
        void anchorBeatgrid() noexcept;
        double getNativeBpm() const noexcept { return nativeBpm; }
        double getFirstBeat() const noexcept { return firstBeat; }
        /** Nombre de temps depuis le 1er temps de la grille, à la position entendue (0 sans BPM). */
        double getBeats() const noexcept;
        double getSamplesPerBeat() const noexcept;

        void setQuantize (bool shouldQuantize) noexcept { quantize = shouldQuantize; }

        /** Hot cues : vide = pose ici ; sinon saute (et devient le point CUE à l'arrêt). */
        void hotCue (int index) noexcept;
        void setHotCue (int index, double positionInTrackSamples) noexcept;
        void deleteHotCue (int index) noexcept;
        double getHotCue (int index) const noexcept { return hotCues[(size_t) juce::jlimit (0, numHotCues - 1, index)]; }

        /** Boucles. autoLoop : boucle de n temps depuis le temps en cours (0 : coupe la boucle). */
        void loopIn() noexcept;
        void loopOut() noexcept;
        void autoLoop (double beats) noexcept;
        void exitLoop() noexcept;
        void resizeLoop (double factor) noexcept;
        void beatJump (double beats) noexcept;
        bool isLooping() const noexcept { return looping; }
        double getLoopStart() const noexcept { return loopStart; }
        double getLoopEnd() const noexcept { return loopEnd; }

        /** Écrit le son du deck (stéréo) dans left et right.
            allowReseed = false : si le Key Lock doit repartir (saut, départ), ce bloc reste en lecture
            simple et le Key Lock repart au bloc suivant (pour ne pas cumuler deux départs coûteux). */
        void render (float* left, float* right, int numSamples, bool allowReseed = true) noexcept;
        /** Pareil, avec la voix à part quand isSplit() : left / right reçoivent l'instrumental,
            vocalLeft / vocalRight la voix (sinon tout est dans left / right et la voix est muette). */
        void render (float* left, float* right, float* vocalLeft, float* vocalRight, int numSamples,
                     bool allowReseed = true) noexcept;
        /** Le dernier rendu a relancé le Key Lock (le calcul le plus lourd du deck). */
        bool didReseed() const noexcept { return reseeded; }

        const LoadedTrack* getTrack() const noexcept { return track; }
        const StemSet* getStems() const noexcept     { return stems; }
        bool isPlaying() const noexcept              { return playing || previewing; }
        bool isPlayingForward() const noexcept       { return playing; }
        double getPosition() const noexcept          { return position; }
        double getCuePoint() const noexcept          { return cuePoint; }
        double getLength() const noexcept            { return trackLength; }
        double getTrackRate() const noexcept         { return trackRate; }

    private:
        struct KeyLock;

        void readFrame (double where, float& left, float& right) const noexcept;
        void readFrame (double where, bool separateVocals, float& left, float& right,
                        float& vocalLeft, float& vocalRight) const noexcept;
        void jumpTo (double newPosition) noexcept;
        void updateTargetGain() noexcept;
        void updateIncrement() noexcept;
        double snap (double where) const noexcept;
        double beatLength() const noexcept;
        void renderVarispeed (float* left, float* right, float* vocalLeft, float* vocalRight, int numSamples) noexcept;
        void renderKeyLocked (float* left, float* right, float* vocalLeft, float* vocalRight, int numSamples,
                              bool wantSplit, bool allowReseed) noexcept;
        void advanceGain() noexcept;
        void handleLoopAndEnd() noexcept;

        const LoadedTrack* track = nullptr;
        const StemSet* stems = nullptr;
        std::array<float, numParts> partGains { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
        std::array<float, numParts> partGainsNow { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
        bool useStems = false;
        bool splitWanted = false, split = false;
        std::array<std::vector<float>, 2> vocalScratch;

        double trackRate = 48000.0;
        double trackLength = 0.0;        // en échantillons du morceau
        double deviceRate = 48000.0;
        double tempoRatio = 1.0;
        double increment = 1.0;          // échantillons du morceau par échantillon de sortie
        double position = 0.0;           // position entendue
        double cuePoint = 0.0;
        bool playing = false;
        bool previewing = false;         // CUE tenu à l'arrêt
        float gain = 0.0f, targetGain = 0.0f, gainStep = 1.0f;
        double fadePosition = 0.0, fadeSpeed = 1.0;
        float fadeGain = 0.0f;

        // Jog
        bool scratching = false;
        double scratchTarget = 0.0;      // où la main a amené le disque
        double speed = 0.0;              // vitesse réelle (lissée pendant le scratch)
        bool rampingSpeed = false;
        double nudgeRemaining = 0.0;

        // Grille, hot cues, boucles
        double nativeBpm = 0.0, firstBeat = 0.0;
        bool quantize = true;
        std::array<double, numHotCues> hotCues {};
        double loopStart = -1.0, loopEnd = -1.0;
        bool looping = false;

        // Key Lock
        bool keyLockWanted = false;
        bool reseeded = false;
        std::unique_ptr<KeyLock> keyLock;

        JUCE_DECLARE_NON_COPYABLE (DeckPlayer)
    };
}
