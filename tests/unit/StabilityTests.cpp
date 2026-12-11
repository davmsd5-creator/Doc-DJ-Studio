// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Etape 20 : charge du processeur et stabilite du rendu audio.

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <random>

#include "AllocationCounter.h"
#include "AudioEngine/AudioRenderer.h"
#include "EffectsEngine/SamplerBank.h"
#include "StemsEngine/StemsService.h"

using docdj::AudioCommand;

namespace
{
    constexpr double rate = 48000.0;

    std::shared_ptr<docdj::LoadedTrack> makeMusic (double seconds, double bpm, unsigned seed)
    {
        auto track = std::make_shared<docdj::LoadedTrack>();
        const auto n = (int) (seconds * rate);
        track->audio.setSize (2, n);
        std::mt19937 random (seed);
        std::normal_distribution<float> noise (0.0f, 0.1f);
        for (int i = 0; i < n; ++i)
        {
            const auto t = i / rate;
            const auto beat = std::fmod (t, 60.0 / bpm);
            const auto v = (float) (0.4 * std::sin (juce::MathConstants<double>::twoPi * 55.0 * t) * std::exp (-beat * 8.0)
                                    + 0.1 * std::sin (juce::MathConstants<double>::twoPi * 440.0 * t)) + noise (random) * (float) std::exp (-beat * 30.0);
            track->audio.setSample (0, i, v);
            track->audio.setSample (1, i, v * 0.9f);
        }
        track->info.sampleRate = rate;
        track->info.lengthInSamples = n;
        return track;
    }

    std::shared_ptr<docdj::StemSet> makeStems (const docdj::LoadedTrack& track)
    {
        const auto n = track.audio.getNumSamples();
        juce::AudioBuffer<float> a (2, n), b (2, n), c (2, n);
        for (auto* buffer : { &a, &b, &c })
        {
            buffer->makeCopyOf (track.audio);
            buffer->applyGain (0.25f);
        }
        return docdj::StemsService::buildStemSet (track, std::move (a), std::move (b), std::move (c));
    }
}

TEST_CASE ("Charge : 2 decks avec Key Lock, stems, SYNC, 2 effets (dont un sur la voix) et le sampler", "[stabilite][charge]")
{
    const auto trackA = makeMusic (40.0, 124.0, 1), trackB = makeMusic (40.0, 122.0, 2);
    const auto stemsA = makeStems (*trackA), stemsB = makeStems (*trackB);
    const auto sample = docdj::makeBuiltInSample (0, rate);

    docdj::AudioRenderer renderer;
    renderer.prepare (rate);
    renderer.post (AudioCommand::load (0, trackA.get(), 1));
    renderer.post (AudioCommand::load (1, trackB.get(), 2));
    for (int d = 0; d < 2; ++d)
    {
        renderer.post (AudioCommand::forDeck (AudioCommand::Type::setBeatgrid, d, d == 0 ? 124.0 : 122.0, 0.0));
        auto stems = AudioCommand::forDeck (AudioCommand::Type::setStems, d, 0.0, 0.0, (std::uint64_t) (10 + d));
        stems.track = d == 0 ? stemsA.get() : stemsB.get();
        renderer.post (stems);
        auto& c = renderer.getDeckControls (d);
        c.keyLock = true;
        c.stemLevel[0] = 0.5f;
        c.stemMute[3] = d == 1;
        renderer.post (AudioCommand::forDeck (AudioCommand::Type::setPlaying, d, 1.0));
    }
    auto loadSample = AudioCommand::forDeck (AudioCommand::Type::loadSample, 0, 0.0, 0.0, 20);
    loadSample.track = sample.get();
    renderer.post (loadSample);
    renderer.getDeckControls (1).sync = true;
    renderer.getDeckControls (0).pitch = 0.3f;
    for (int u = 0; u < 2; ++u)
    {
        auto& fx = renderer.getFxParameters (u);
        fx.type = u == 0 ? docdj::FxParameters::echo : docdj::FxParameters::reverb;
        fx.on = true;
        fx.deck = u;
        fx.source = u == 0 ? docdj::FxParameters::vocal : docdj::FxParameters::ensemble;   // voix à part sur le Deck A
    }

    std::vector<float> buffers[4];
    float* outputs[4];
    for (int c = 0; c < 4; ++c)
    {
        buffers[c].assign (256, 0.0f);
        outputs[c] = buffers[c].data();
    }

    const int blocks = (int) (20.0 * rate / 256);
    double worstBlock = 0.0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < blocks; ++i)
    {
        if (i % 400 == 0)
            renderer.post (AudioCommand::forDeck (AudioCommand::Type::triggerSample, 0, 1.0));
        if (i % 700 == 0)
            renderer.post (AudioCommand::forDeck (AudioCommand::Type::hotCue, 0, 1.0, 0.0, 0));
        const auto t0 = std::chrono::steady_clock::now();
        renderer.render (outputs, 4, 256);
        const auto took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        if (took > 0.2 * 256.0 / rate && std::getenv ("DOCDJ_TRACE_BLOCKS") != nullptr)
            printf ("bloc %d : %.1f %%\n", i, took / (256.0 / rate) * 100.0);
        worstBlock = juce::jmax (worstBlock, took);
        for (int c = 0; c < 4; ++c)
            for (auto v : buffers[c])
                REQUIRE (std::isfinite (v));
    }
    const auto seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    const auto load = seconds / 20.0;
    const auto blockTime = 256.0 / rate;
    WARN ("Charge moyenne : " << juce::String (load * 100.0, 1) << " % d'un cœur ; pire bloc : "
                              << juce::String (worstBlock / blockTime * 100.0, 1) << " % du temps disponible");

    // Large marge pour les machines de GitHub : le rendu doit aller au moins 3 fois plus vite que le temps réel.
    CHECK (load < 0.33);
}

TEST_CASE ("Stabilité : 20 000 commandes et réglages au hasard, jamais de son fou ni d'allocation", "[stabilite]")
{
    const auto track = makeMusic (10.0, 120.0, 3);
    const auto stems = makeStems (*track);

    docdj::AudioRenderer renderer;
    renderer.prepare (rate);
    renderer.post (AudioCommand::load (0, track.get(), 1));
    renderer.post (AudioCommand::load (1, track.get(), 2));

    std::vector<float> buffers[4];
    float* outputs[4];
    for (int c = 0; c < 4; ++c)
    {
        buffers[c].assign (512, 0.0f);
        outputs[c] = buffers[c].data();
    }
    renderer.render (outputs, 4, 512);

    std::mt19937 random (42);
    std::uniform_real_distribution<double> any (-2.0, 40.0);
    std::uniform_real_distribution<float> unit (-1.5f, 1.5f);
    std::uniform_int_distribution<int> pickType (0, (int) AudioCommand::Type::clockShiftPhase);

    const docdj::test::ScopedAllocationCounter counter;
    for (int i = 0; i < 20000; ++i)
    {
        auto type = (AudioCommand::Type) pickType (random);
        if (type == AudioCommand::Type::loadTrack || type == AudioCommand::Type::setTestToneEnabled)
            type = AudioCommand::Type::seek;
        const auto deck = i % 2;
        const auto value = any (random);
        renderer.post (AudioCommand::forDeck (type, deck, type == AudioCommand::Type::seek ? value * rate : value,
                                              value, (std::uint64_t) (i % 9)));
        if (i % 50 == 0)
        {
            auto s = AudioCommand::forDeck (AudioCommand::Type::setStems, deck, 0.0, 0.0, (std::uint64_t) (100 + i));
            s.track = (i / 50) % 2 ? stems.get() : nullptr;
            renderer.post (s);
        }

        auto& c = renderer.getDeckControls (deck);
        c.pitch = unit (random);
        c.bend = unit (random);
        c.keyLock = (i / 7) % 2 == 0;
        c.sync = (i / 13) % 2 == 0;
        c.jogTouched = (i / 31) % 3 == 0;
        c.addJogTurns (unit (random) * 0.1);
        c.stemLevel[(size_t) (i % 4)] = unit (random);
        auto& fx = renderer.getFxParameters (deck);
        fx.type = i % docdj::FxParameters::numTypes;
        fx.on = (i / 11) % 2 == 0;
        fx.depth = unit (random);
        fx.beats = 0.125f + std::abs (unit (random)) * 6.0f;
        renderer.getMixerParameters().crossfader = unit (random);
        renderer.getMixerParameters().channels[(size_t) deck].filter = unit (random);
        renderer.getClockParameters().source = i % 4;

        if (i % 10 == 0)
        {
            renderer.render (outputs, 4, (i % 3 + 1) * 160);
            for (int ch = 0; ch < 4; ++ch)
                for (int k = 0; k < (i % 3 + 1) * 160; ++k)
                {
                    REQUIRE (std::isfinite (buffers[ch][(size_t) k]));
                    REQUIRE (std::abs (buffers[ch][(size_t) k]) <= 1.0f);
                }
        }
    }
    REQUIRE (counter.count() == 0);
}
