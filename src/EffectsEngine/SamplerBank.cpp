// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "EffectsEngine/SamplerBank.h"

#include <cmath>
#include <random>

namespace docdj
{
    void SamplerBank::prepare (double sampleRate) noexcept
    {
        rate = sampleRate > 0.0 ? sampleRate : 48000.0;
        step = (float) (1.0 / (0.003 * rate));
        for (auto& s : slots)
            s.increment = s.sound != nullptr ? s.sound->sampleRate / rate : 1.0;
    }

    void SamplerBank::setSound (int slot, const SampleSound* sound) noexcept
    {
        if (slot < 0 || slot >= numSlots)
            return;
        auto& s = slots[(size_t) slot];
        s = {};
        s.sound = sound;
        s.increment = sound != nullptr ? sound->sampleRate / rate : 1.0;
    }

    void SamplerBank::trigger (int slot, bool play) noexcept
    {
        if (slot < 0 || slot >= numSlots)
            return;
        auto& s = slots[(size_t) slot];
        if (s.sound == nullptr)
            return;
        if (s.playing)
        {
            s.fadePosition = s.position;   // l'ancien départ s'éteint en 3 ms
            s.fadeOut = s.gain;
        }
        s.playing = play;
        s.position = 0.0;
        s.gain = play ? 0.0f : s.gain;
    }

    void SamplerBank::render (float* left, float* right, int numSamples, float volume) noexcept
    {
        std::array<float, numSlots> gains;
        gains.fill (1.0f);
        render (left, right, numSamples, volume, gains, {});
    }

    void SamplerBank::render (float* left, float* right, int numSamples, float volume,
                              const std::array<float, numSlots>& gains, const std::array<double, numSlots>& tempos) noexcept
    {
        juce::FloatVectorOperations::clear (left, numSamples);
        juce::FloatVectorOperations::clear (right, numSamples);
        const auto master = volume * volume;   // courbe carrée, comme les faders

        for (size_t index = 0; index < slots.size(); ++index)
        {
            auto& s = slots[index];
            if (s.sound == nullptr || (! s.playing && s.fadeOut <= 0.0f))
                continue;
            const auto& audio = s.sound->audio;
            const auto length = audio.getNumSamples();
            const auto* l = audio.getReadPointer (0);
            const auto* r = audio.getReadPointer (audio.getNumChannels() > 1 ? 1 : 0);
            const auto g = juce::jlimit (0.0f, 1.0f, gains[index]);
            const auto level = master * g * g;

            // Synchro : petite correction de vitesse vers le tempo suivi (le son est déjà étiré
            // au bon tempo à quelques dixièmes de % près par le service des samples).
            auto increment = s.increment;
            if (tempos[index] > 0.0 && s.sound->bpm > 0.0)
                increment *= juce::jlimit (0.5, 2.0, tempos[index] / s.sound->bpm);

            auto read = [&] (double where, float& outL, float& outR)
            {
                const auto i = (int) where;
                const auto frac = (float) (where - i);
                if (i < 0 || i + 1 >= length)
                {
                    outL = outR = 0.0f;
                    return;
                }
                outL = l[i] + (l[i + 1] - l[i]) * frac;
                outR = r[i] + (r[i + 1] - r[i]) * frac;
            };

            for (int i = 0; i < numSamples; ++i)
            {
                float a, b;
                if (s.fadeOut > 0.0f)
                {
                    read (s.fadePosition, a, b);
                    left[i] += a * s.fadeOut * level;
                    right[i] += b * s.fadeOut * level;
                    s.fadePosition += increment;
                    s.fadeOut = juce::jmax (0.0f, s.fadeOut - step);
                }
                if (s.playing)
                {
                    s.gain = juce::jmin (1.0f, s.gain + step);
                    read (s.position, a, b);
                    left[i] += a * s.gain * level;
                    right[i] += b * s.gain * level;
                    s.position += increment;
                    if (s.position >= length - 1)
                        s.playing = false;
                }
            }
        }
    }

    std::shared_ptr<SampleSound> makeBuiltInSample (int index, double sampleRate)
    {
        static const char* names[] = { "HORN", "SIREN", "LASER", "BOOM", "RISER", "SCRATCH", "CLAP", "DROP" };
        auto sound = std::make_shared<SampleSound>();
        sound->sampleRate = sampleRate;
        sound->name = names[juce::jlimit (0, 7, index)];
        const double seconds[] = { 1.6, 2.4, 0.6, 1.5, 4.0, 0.5, 0.4, 1.8 };
        const auto n = (int) (seconds[juce::jlimit (0, 7, index)] * sampleRate);
        sound->audio.setSize (2, n);
        auto* out = sound->audio.getWritePointer (0);
        std::mt19937 random ((unsigned) index + 11u);
        std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
        constexpr double twoPi = juce::MathConstants<double>::twoPi;
        double phase = 0.0, phase2 = 0.0;

        for (int i = 0; i < n; ++i)
        {
            const auto t = i / sampleRate;
            const auto u = t / (n / sampleRate);   // de 0 à 1
            const auto env = juce::jmin (1.0, t * 80.0) * juce::jmin (1.0, (1.0 - u) * 12.0);
            double v = 0.0;
            switch (index)
            {
                case 0: { // corne : trois dents de scie un peu désaccordées, attaque en pulsations
                    const auto f = 440.0 * (1.0 + 0.006 * std::sin (twoPi * 6.0 * t));
                    for (double k : { 1.0, 1.26, 1.5 })
                        v += 2.0 * std::fmod (f * k * t, 1.0) - 1.0;
                    v *= 0.22 * (u < 0.5 ? (std::fmod (t, 0.2) < 0.15 ? 1.0 : 0.3) : 1.0);
                    break; }
                case 1: { // sirène
                    phase += twoPi * (700.0 + 500.0 * std::sin (twoPi * 1.2 * t)) / sampleRate;
                    v = 0.5 * std::sin (phase);
                    break; }
                case 2: { // laser
                    phase += twoPi * (3000.0 * std::exp (-t * 8.0) + 150.0) / sampleRate;
                    v = 0.5 * (std::sin (phase) > 0.0 ? 1.0 : -1.0) * std::exp (-t * 4.0);
                    break; }
                case 3: { // boum
                    phase += twoPi * (40.0 + 120.0 * std::exp (-t * 20.0)) / sampleRate;
                    v = 0.9 * std::sin (phase) * std::exp (-t * 2.5) + 0.2 * noise (random) * std::exp (-t * 30.0);
                    break; }
                case 4: { // montée de bruit filtré
                    phase2 += (noise (random) - phase2) * (0.02 + 0.5 * u);
                    v = 0.6 * phase2 * u;
                    break; }
                case 5: { // « scratch » : aller-retour rapide d'un son
                    phase += twoPi * 900.0 * std::sin (twoPi * 4.0 * t) / sampleRate;
                    v = 0.4 * std::sin (phase) * (0.5 + 0.5 * noise (random));
                    break; }
                case 6: // clap
                    v = 0.6 * noise (random) * (std::exp (-t * 40.0) + 0.6 * std::exp (-std::abs (t - 0.012) * 300.0));
                    break;
                default: { // chute : sinus qui descend, avec écho
                    phase += twoPi * (220.0 * std::pow (0.25, u)) / sampleRate;
                    v = 0.5 * std::sin (phase);
                    break; }
            }
            out[i] = (float) (v * env);
        }
        sound->audio.copyFrom (1, 0, sound->audio, 0, 0, n);
        return sound;
    }
}
