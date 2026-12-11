// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Etapes 17 et 17 bis : effets cales sur le BPM et sampler.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "AllocationCounter.h"
#include "EffectsEngine/BeatFx.h"
#include "EffectsEngine/SamplerBank.h"

using Catch::Approx;
using docdj::BeatFx;
using docdj::FxParameters;

namespace
{
    constexpr double rate = 48000.0;

    struct Run
    {
        std::vector<float> left, right;
    };

    /** Fait passer un signal dans l'effet, par blocs de 256. */
    Run runFx (BeatFx& fx, FxParameters& p, const std::function<float (int)>& signal, int numSamples, double bpm = 120.0)
    {
        Run run;
        run.left.resize ((size_t) numSamples);
        run.right.resize ((size_t) numSamples);
        for (int i = 0; i < numSamples; ++i)
            run.left[(size_t) i] = run.right[(size_t) i] = signal (i);
        for (int start = 0; start < numSamples; start += 256)
            fx.process (run.left.data() + start, run.right.data() + start, juce::jmin (256, numSamples - start), p, bpm);
        return run;
    }

    // 437 Hz : pas un nombre entier de périodes dans un temps (sinon le ROLL rejoue la même chose).
    float sine (int i) { return 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 437.0 * i / rate); }
}

TEST_CASE ("Effets : chacun change le son, sans valeur folle, puis s'efface tout seul", "[effets]")
{
    for (int type = 0; type < FxParameters::numTypes; ++type)
    {
        INFO ("Effet " << FxParameters::getName (type));
        BeatFx fx;
        fx.prepare (rate);
        FxParameters p;
        p.type = type;
        p.depth = 0.8f;
        p.on = true;

        const auto on = runFx (fx, p, sine, (int) rate);
        double difference = 0.0;
        for (int i = (int) (0.5 * rate); i < (int) rate; ++i)
        {
            REQUIRE (std::isfinite (on.left[(size_t) i]));
            REQUIRE (std::abs (on.left[(size_t) i]) < 4.0f);
            difference += std::abs (on.left[(size_t) i] - sine (i));
        }
        CHECK (difference / (0.5 * rate) > 0.01);

        // Éteint : après la traîne, le son repasse tel quel.
        p.on = false;
        runFx (fx, p, sine, (int) (6.0 * rate));
        REQUIRE_FALSE (fx.isActive());
        const auto off = runFx (fx, p, sine, 4800);
        for (int i = 0; i < 4800; ++i)
            REQUIRE (off.left[(size_t) i] == sine (i));
    }
}

TEST_CASE ("Écho : la répétition tombe sur le temps (1/2 temps à 120 BPM = 0,25 s)", "[effets]")
{
    BeatFx fx;
    fx.prepare (rate);
    FxParameters p;
    p.type = FxParameters::echo;
    p.beats = 0.5f;
    p.depth = 1.0f;
    p.on = true;

    runFx (fx, p, [] (int) { return 0.0f; }, 4800);   // le dosage monte
    const auto out = runFx (fx, p, [] (int i) { return i == 0 ? 1.0f : 0.0f; }, (int) (0.4 * rate));
    int peak = 1000;
    for (int i = 1000; i < (int) out.left.size(); ++i)
        if (std::abs (out.left[(size_t) i]) > std::abs (out.left[(size_t) peak]))
            peak = i;
    CHECK (peak == Approx (0.25 * rate).margin (48.0));
}

TEST_CASE ("Effets : aucune allocation dans le rendu", "[effets][memoire]")
{
    BeatFx fx;
    fx.prepare (rate);
    FxParameters p;
    std::vector<float> l (512, 0.1f), r (512, 0.1f);
    const docdj::test::ScopedAllocationCounter counter;
    for (int type = 0; type < FxParameters::numTypes; ++type)
    {
        p.type = type;
        p.on = true;
        for (int i = 0; i < 50; ++i)
            fx.process (l.data(), r.data(), 512, p, 128.0);
        p.on = false;
        for (int i = 0; i < 20; ++i)
            fx.process (l.data(), r.data(), 512, p, 128.0);
    }
    REQUIRE (counter.count() == 0);
}

TEST_CASE ("Sampler : jouer, rejouer du début, fin du son, sans allocation", "[sampler]")
{
    const auto sound = docdj::makeBuiltInSample (3, rate);   // BOOM, 1,5 s
    REQUIRE (sound->name == "BOOM");
    REQUIRE (sound->audio.getMagnitude (0, sound->audio.getNumSamples()) > 0.3f);

    docdj::SamplerBank bank;
    bank.prepare (rate);
    bank.setSound (2, sound.get());
    std::vector<float> l (512), r (512);

    const docdj::test::ScopedAllocationCounter counter;
    bank.render (l.data(), r.data(), 512, 1.0f);
    REQUIRE (juce::FloatVectorOperations::findMaximum (l.data(), 512) == 0.0f);

    bank.trigger (2, true);
    REQUIRE (bank.isPlaying (2));
    float peak = 0.0f;
    for (int i = 0; i < 40; ++i)
    {
        bank.render (l.data(), r.data(), 512, 1.0f);
        for (auto v : l)
            peak = juce::jmax (peak, std::abs (v));
    }
    CHECK (peak > 0.3f);

    bank.trigger (2, true);   // rejoue du début
    bank.render (l.data(), r.data(), 512, 1.0f);
    REQUIRE (bank.isPlaying (2));

    for (int i = 0; i < 200; ++i)
        bank.render (l.data(), r.data(), 512, 1.0f);
    REQUIRE_FALSE (bank.isPlaying (2));
    REQUIRE (counter.count() == 0);

    for (int i = 0; i < 8; ++i)
        CHECK (docdj::makeBuiltInSample (i, rate)->audio.getNumSamples() > 1000);
}
