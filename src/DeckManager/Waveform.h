// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <cstdint>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** La waveform d'un morceau, calculée une fois au chargement (hors du thread audio).
        Pour chaque tranche de samplesPerBin échantillons : la crête des graves, des médiums
        et des aigus (0 à 255). Les vues la dessinent en 3 couleurs. */
    struct WaveformData
    {
        static constexpr int samplesPerBin = 128;

        std::vector<std::uint8_t> low, mid, high;

        int getNumBins() const noexcept { return (int) low.size(); }

        /** Crêtes maximales des tranches [from, to[ (bornées), de 0 à 1. */
        void getPeaks (double fromBin, double toBin, float& lowPeak, float& midPeak, float& highPeak) const noexcept;
    };

    /** Graves sous 250 Hz, aigus au-dessus de 2,5 kHz, médiums entre les deux. */
    WaveformData computeWaveform (const juce::AudioBuffer<float>& audio, double sampleRate);
}
