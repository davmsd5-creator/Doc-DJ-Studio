// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <atomic>

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** Un son du sampler, en mémoire (stéréo). Ne change plus une fois créé. */
    struct SampleSound
    {
        juce::AudioBuffer<float> audio;
        double sampleRate = 48000.0;
        juce::String name;
    };

    struct SamplerParameters
    {
        std::atomic<float> volume { 0.8f };   // de 0 à 1
    };

    /** Le sampler, dans le thread audio : 8 emplacements, chacun joue son son une fois (un nouvel
        appui le relance au début), avec fondus pour éviter les clics. Ajouté au Master. */
    class SamplerBank
    {
    public:
        static constexpr int numSlots = 8;

        void prepare (double sampleRate) noexcept;
        void setSound (int slot, const SampleSound* sound) noexcept;
        void trigger (int slot, bool play) noexcept;

        /** Écrit (remplace) le son du sampler dans left et right. */
        void render (float* left, float* right, int numSamples, float volume) noexcept;

        bool isPlaying (int slot) const noexcept { return slots[(size_t) slot].playing; }

    private:
        struct Slot
        {
            const SampleSound* sound = nullptr;
            double position = 0.0, increment = 1.0;
            bool playing = false;
            float gain = 0.0f, fadeOut = 0.0f;
            double fadePosition = 0.0;
        };
        std::array<Slot, numSlots> slots;
        double rate = 48000.0;
        float step = 0.01f;
    };

    /** Sons de départ, fabriqués par le logiciel (aucun fichier, aucun droit d'auteur) :
        corne, sirène, laser, boum, et quatre autres. index de 0 à 7. */
    std::shared_ptr<SampleSound> makeBuiltInSample (int index, double sampleRate = 48000.0);
}
