// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "EffectsEngine/BeatFx.h"

#include <cmath>

namespace docdj
{
    namespace
    {
        constexpr double maxDelaySeconds = 10.0;
        constexpr int shortDelaySize = 2048;
        constexpr float twoPi = juce::MathConstants<float>::twoPi;
    }

    void BeatFx::prepare (double sampleRate)
    {
        rate = sampleRate > 0.0 ? sampleRate : 48000.0;
        for (auto& d : delay)
            d.assign ((size_t) (maxDelaySeconds * rate) + 1, 0.0f);
        for (auto& d : shortDelay)
            d.assign (shortDelaySize, 0.0f);
        for (auto& d : dryCopy)
            d.assign (8192, 0.0f);
        reverb.setSampleRate (rate);
        reset();
    }

    void BeatFx::reset() noexcept
    {
        for (auto& d : delay)
            std::fill (d.begin(), d.end(), 0.0f);
        for (auto& d : shortDelay)
            std::fill (d.begin(), d.end(), 0.0f);
        reverb.reset();
        writeIndex = shortIndex = 0;
        wet = inputGain = 0.0f;
        tailSamples = 0;
        echoDamp = {};
        allpass = {};
        phaserFeedback = {};
        rolling = false;
        held = {};
        holdCounter = 0;
        lfoPhase = 0.0;
    }

    void BeatFx::process (float* left, float* right, int numSamples, const FxParameters& p, double bpm) noexcept
    {
        const auto type = juce::jlimit (0, FxParameters::numTypes - 1, p.type.load (std::memory_order_relaxed));
        const bool on = p.on.load (std::memory_order_relaxed);
        const auto depth = juce::jlimit (0.0f, 1.0f, p.depth.load (std::memory_order_relaxed));
        const auto beats = juce::jlimit (0.125, 8.0, (double) p.beats.load (std::memory_order_relaxed));
        const auto beatSeconds = beats * 60.0 / (bpm > 0.0 ? bpm : 120.0);

        if (type != currentType)
        {
            // Nouvel effet : on repart propre (la traîne de l'ancien s'arrête).
            const auto keepWet = wet;
            reset();
            wet = keepWet;
            currentType = type;
        }

        if (! on && ! isActive())
            return;   // rien à faire : le son passe tel quel

        // Lissage du dosage (≈ 20 ms), pour allumer et éteindre sans clic.
        const auto alpha = 1.0f - std::exp (-(float) numSamples / (0.02f * (float) rate));
        wet += ((on ? depth : 0.0f) - wet) * alpha;
        inputGain += ((on ? 1.0f : 0.0f) - inputGain) * alpha;

        switch (type)
        {
            case FxParameters::echo:    processEcho (left, right, numSamples, beatSeconds, depth); break;
            case FxParameters::reverb:  processReverb (left, right, numSamples, beatSeconds); break;
            case FxParameters::flanger: processFlanger (left, right, numSamples, beatSeconds); break;
            case FxParameters::phaser:  processPhaser (left, right, numSamples, beatSeconds); break;
            case FxParameters::roll:    processRoll (left, right, numSamples, beatSeconds, on); break;
            case FxParameters::crush:   processCrush (left, right, numSamples, depth); break;
            default: break;
        }

        tailSamples = on ? (int) (4.0 * rate) : juce::jmax (0, tailSamples - numSamples);
    }

    void BeatFx::processEcho (float* l, float* r, int n, double beatSeconds, float depth) noexcept
    {
        const auto size = (int) delay[0].size();
        const auto delaySamples = juce::jlimit (1, size - 1, (int) (beatSeconds * rate));
        const auto feedback = 0.35f + 0.4f * depth;
        const auto damp = 0.35f;   // les répétitions s'assombrissent
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            auto readIndex = writeIndex - delaySamples;
            if (readIndex < 0)
                readIndex += size;
            for (size_t c = 0; c < 2; ++c)
            {
                const auto delayed = delay[c][(size_t) readIndex];
                echoDamp[c] += (delayed - echoDamp[c]) * (1.0f - damp);
                delay[c][(size_t) writeIndex] = io[c][i] * inputGain + echoDamp[c] * feedback;
                io[c][i] += delayed * juce::jmax (wet, tailLevel());
            }
            if (++writeIndex >= size)
                writeIndex = 0;
        }
    }

    void BeatFx::processReverb (float* l, float* r, int n, double beatSeconds) noexcept
    {
        juce::Reverb::Parameters parameters;
        parameters.roomSize = juce::jlimit (0.3f, 0.95f, 0.55f + 0.12f * (float) std::log2 (juce::jmax (0.125, beatSeconds * 2.0)));
        parameters.damping = 0.4f;
        parameters.wetLevel = 1.0f;
        parameters.dryLevel = 0.0f;
        parameters.width = 1.0f;
        reverb.setParameters (parameters);

        for (int start = 0; start < n; start += (int) dryCopy[0].size())
        {
            const auto count = juce::jmin ((int) dryCopy[0].size(), n - start);
            for (int i = 0; i < count; ++i)
            {
                dryCopy[0][(size_t) i] = l[start + i] * inputGain;
                dryCopy[1][(size_t) i] = r[start + i] * inputGain;
            }
            reverb.processStereo (dryCopy[0].data(), dryCopy[1].data(), count);
            const auto level = juce::jmax (wet, tailLevel());
            for (int i = 0; i < count; ++i)
            {
                l[start + i] += level * dryCopy[0][(size_t) i];
                r[start + i] += level * dryCopy[1][(size_t) i];
            }
        }
    }

    void BeatFx::processFlanger (float* l, float* r, int n, double beatSeconds) noexcept
    {
        const auto lfoStep = 1.0 / juce::jmax (0.05, beatSeconds * 4.0) / rate;   // un cycle en 4 × la durée
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const auto mod = 0.5f + 0.5f * (float) std::sin (twoPi * lfoPhase);
            lfoPhase = std::fmod (lfoPhase + lfoStep, 1.0);
            const auto delaySamples = (0.0008f + 0.0045f * mod) * (float) rate;
            for (size_t c = 0; c < 2; ++c)
            {
                auto pos = (float) shortIndex - delaySamples - (c == 1 ? 0.0003f * (float) rate : 0.0f);
                while (pos < 0.0f)
                    pos += shortDelaySize;
                const auto i0 = (int) pos;
                const auto frac = pos - (float) i0;
                const auto a = shortDelay[c][(size_t) (i0 % shortDelaySize)];
                const auto b = shortDelay[c][(size_t) ((i0 + 1) % shortDelaySize)];
                const auto delayed = a + (b - a) * frac;
                shortDelay[c][(size_t) shortIndex] = io[c][i] + delayed * 0.6f;
                io[c][i] = io[c][i] * (1.0f - 0.5f * wet) + delayed * wet * 0.7f;
            }
            shortIndex = (shortIndex + 1) % shortDelaySize;
        }
    }

    void BeatFx::processPhaser (float* l, float* r, int n, double beatSeconds) noexcept
    {
        const auto lfoStep = 1.0 / juce::jmax (0.05, beatSeconds * 4.0) / rate;
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const auto mod = 0.5f + 0.5f * (float) std::sin (twoPi * lfoPhase);
            lfoPhase = std::fmod (lfoPhase + lfoStep, 1.0);
            const auto frequency = 200.0f * std::pow (8.0f, mod);   // 200 Hz à 1,6 kHz
            const auto t = std::tan (juce::MathConstants<float>::pi * frequency / (float) rate);
            const auto coefficient = (t - 1.0f) / (t + 1.0f);
            for (size_t c = 0; c < 2; ++c)
            {
                auto x = io[c][i] + phaserFeedback[c] * 0.5f;
                for (auto& state : allpass[c])
                {
                    const auto y = coefficient * x + state;
                    state = x - coefficient * y;
                    x = y;
                }
                phaserFeedback[c] = x;
                io[c][i] = io[c][i] * (1.0f - 0.5f * wet) + x * wet * 0.7f;
            }
        }
    }

    void BeatFx::processRoll (float* l, float* r, int n, double beatSeconds, bool on) noexcept
    {
        const auto size = (int) delay[0].size();
        float* io[2] = { l, r };
        if (on && ! rolling)
        {
            rolling = true;
            rollStart = writeIndex;
            rollLength = juce::jlimit (64, size / 2, (int) (beatSeconds * rate));
            rollPosition = 0;
        }
        if (! on && wet < 1.0e-4f)
            rolling = false;

        for (int i = 0; i < n; ++i)
        {
            for (size_t c = 0; c < 2; ++c)
            {
                const auto input = io[c][i];
                delay[c][(size_t) writeIndex] = input;
                if (rolling)
                {
                    // Le bout enregistré au moment de l'appui, rejoué en boucle (le début en direct).
                    auto index = rollStart + rollPosition;
                    if (index >= size)
                        index -= size;
                    const auto repeated = delay[c][(size_t) index];
                    io[c][i] = input * (1.0f - wet) + repeated * wet;
                }
            }
            if (rolling && ++rollPosition >= rollLength)
                rollPosition = 0;
            if (++writeIndex >= size)
                writeIndex = 0;
        }
    }

    void BeatFx::processCrush (float* l, float* r, int n, float depth) noexcept
    {
        const auto levels = std::pow (2.0f, 16.0f - 12.0f * depth);
        const auto hold = 1 + (int) (depth * 15.0f);
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            if (++holdCounter >= hold)
            {
                holdCounter = 0;
                for (size_t c = 0; c < 2; ++c)
                    held[c] = std::round (io[c][i] * levels) / levels;
            }
            for (size_t c = 0; c < 2; ++c)
                io[c][i] = io[c][i] * (1.0f - wet) + held[c] * wet;
        }
    }
}
