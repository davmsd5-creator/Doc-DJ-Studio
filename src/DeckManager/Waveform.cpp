// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DeckManager/Waveform.h"

#include <cmath>

namespace docdj
{
    void WaveformData::getPeaks (double fromBin, double toBin, float& lowPeak, float& midPeak, float& highPeak) const noexcept
    {
        lowPeak = midPeak = highPeak = 0.0f;
        const auto n = getNumBins();
        auto first = (int) std::floor (fromBin);
        auto last = juce::jmax (first + 1, (int) std::ceil (toBin));
        first = juce::jmax (0, first);
        last = juce::jmin (n, last);

        std::uint8_t l = 0, m = 0, h = 0;
        for (int i = first; i < last; ++i)
        {
            l = juce::jmax (l, low[(size_t) i]);
            m = juce::jmax (m, mid[(size_t) i]);
            h = juce::jmax (h, high[(size_t) i]);
        }
        lowPeak = l / 255.0f;
        midPeak = m / 255.0f;
        highPeak = h / 255.0f;
    }

    WaveformData computeWaveform (const juce::AudioBuffer<float>& audio, double sampleRate)
    {
        WaveformData data;
        const auto length = audio.getNumSamples();
        if (length <= 0 || audio.getNumChannels() < 1 || sampleRate <= 0.0)
            return data;

        const auto bins = (length + WaveformData::samplesPerBin - 1) / WaveformData::samplesPerBin;
        data.low.assign ((size_t) bins, 0);
        data.mid.assign ((size_t) bins, 0);
        data.high.assign ((size_t) bins, 0);

        juce::IIRFilter lowPass, highPass;
        lowPass.setCoefficients (juce::IIRCoefficients::makeLowPass (sampleRate, 250.0));
        highPass.setCoefficients (juce::IIRCoefficients::makeHighPass (sampleRate, 2500.0));

        const auto* left = audio.getReadPointer (0);
        const auto* right = audio.getReadPointer (audio.getNumChannels() > 1 ? 1 : 0);

        // Les crêtes sont mises à l'échelle avec une racine : les passages calmes restent visibles.
        auto toByte = [] (float peak) { return (std::uint8_t) juce::jlimit (0, 255, (int) (std::sqrt (juce::jmin (1.0f, peak)) * 255.0f)); };

        for (int bin = 0; bin < bins; ++bin)
        {
            const auto start = bin * WaveformData::samplesPerBin;
            const auto end = juce::jmin (length, start + WaveformData::samplesPerBin);
            float l = 0.0f, m = 0.0f, h = 0.0f;
            for (int i = start; i < end; ++i)
            {
                const auto mono = 0.5f * (left[i] + right[i]);
                const auto lo = lowPass.processSingleSampleRaw (mono);
                const auto hi = highPass.processSingleSampleRaw (mono);
                l = juce::jmax (l, std::abs (lo));
                h = juce::jmax (h, std::abs (hi));
                m = juce::jmax (m, std::abs (mono - lo - hi));
            }
            data.low[(size_t) bin] = toByte (l);
            data.mid[(size_t) bin] = toByte (m);
            data.high[(size_t) bin] = toByte (h);
        }
        return data;
    }
}
