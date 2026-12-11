// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "Mixer/ChannelStrip.h"

namespace docdj
{
    /** Le mixer, dans le thread audio : une voie par deck (gain, EQ, filtre), volumes,
        crossfader, volume Master et protection contre la saturation, plus la préécoute
        au casque (voies en CUE et mélange avec le Master).

        prepare() alloue ; process() n'alloue rien et ne prend aucun verrou.
    */
    class Mixer
    {
    public:
        void prepare (double sampleRate, int maximumBlockSize);

        MixerParameters& getParameters() noexcept     { return parameters; }
        const MixerMeters& getMeters() const noexcept { return meters; }

        /** Mélange les decks. deckBuffers : 2 canaux par deck, traités sur place.
            active : decks qui ont un morceau (les autres sont sautés).
            Écrit le Master, et le casque si headphoneLeft/Right ne sont pas nuls. */
        void process (juce::AudioBuffer<float>& deckBuffers,
                      const std::array<bool, kMaxDecks>& active,
                      int numSamples,
                      float* masterLeft, float* masterRight,
                      float* headphoneLeft, float* headphoneRight,
                      const float* extraLeft = nullptr, const float* extraRight = nullptr) noexcept;

    private:
        MixerParameters parameters;
        MixerMeters meters;

        std::array<ChannelStrip, kMaxDecks> strips;
        std::array<float, kMaxDecks> channelGains {};   // volume × crossfader, lissés
        std::array<float, kMaxDecks> cueGains {};       // 1 quand la voie est en CUE, lissé
        std::array<bool, kMaxDecks> wasActive {};
        float masterGainNow = 1.0f;
        float cueMixCueGain = 1.0f, cueMixMasterGain = 0.0f, headphoneGain = 0.5f;

        juce::AudioBuffer<float> cueBus;   // somme des voies en CUE (avant leur volume)
    };
}
