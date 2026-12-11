// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Etape 13 : analyse BPM, grille et tonalite sur des morceaux de synthese.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <random>

#include "TrackAnalyzer/TrackAnalyzer.h"

using Catch::Approx;

namespace
{
    constexpr double rate = 44100.0;
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    /** Boucle de batterie (grosse caisse sur les temps, caisse claire sur 2 et 4, charleston
        entre les temps), plus des accords tenus : chords = notes MIDI des accords, un par mesure. */
    juce::AudioBuffer<float> makeSong (double bpmValue, double seconds, double offset,
                                       const std::vector<std::vector<int>>& chords, bool drums = true)
    {
        const auto length = (int) (seconds * rate);
        juce::AudioBuffer<float> audio (2, length);
        audio.clear();
        auto* l = audio.getWritePointer (0);
        std::mt19937 random (7);
        std::normal_distribution<float> noise (0.0f, 1.0f);
        const auto beat = 60.0 / bpmValue;

        if (drums)
            for (int k = 0; offset + k * beat < seconds; ++k)
            {
                const auto start = (int) ((offset + k * beat) * rate);
                for (int i = 0; i < 9000 && start + i < length; ++i)
                {
                    const auto t = i / rate;
                    l[start + i] += 0.8f * (float) (std::sin (twoPi * (50.0 * t + 2.0 * (1.0 - std::exp (-t * 30.0)))) * std::exp (-t * 9.0));
                    if (k % 2 == 1 && i < 7000)
                        l[start + i] += 0.25f * noise (random) * (float) std::exp (-t * 25.0);
                }
                const auto hat = (int) ((offset + (k + 0.5) * beat) * rate);
                for (int i = 0; i < 2500 && hat + i < length; ++i)
                    l[hat + i] += 0.1f * noise (random) * (float) std::exp (-i / rate * 70.0);
            }

        if (! chords.empty())
            for (int i = 0; i < length; ++i)
            {
                const auto bar = (int) (i / rate / (4.0 * beat)) % (int) chords.size();
                float sum = 0.0f;
                for (auto note : chords[(size_t) bar])
                {
                    const auto f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
                    sum += (float) (std::sin (twoPi * f * i / rate) + 0.3 * std::sin (twoPi * 2.0 * f * i / rate));
                }
                l[i] += 0.06f * sum;
            }

        audio.copyFrom (1, 0, audio, 0, 0, length);
        return audio;
    }

    double beatError (double found, double expected, double tempo)
    {
        const auto beat = 60.0 / tempo;
        auto d = std::fmod (found - expected, beat);
        if (d > beat / 2) d -= beat;
        if (d < -beat / 2) d += beat;
        return std::abs (d);
    }
}

TEST_CASE ("Analyse : BPM au 0,01 près et grille à moins de 15 ms", "[analyse]")
{
    struct Case { double bpm, offset; };
    for (const auto c : { Case { 128.0, 0.37 }, Case { 100.0, 0.05 }, Case { 93.5, 1.2 }, Case { 174.0, 0.6 }, Case { 120.0, 0.0 } })
    {
        const auto song = makeSong (c.bpm, 60.0, c.offset, {});
        const auto result = docdj::analyzeTrack (song, rate);
        INFO ("BPM attendu " << c.bpm << ", trouvé " << result.bpm << ", 1er temps " << result.firstBeat);
        REQUIRE (result.valid);
        // 174 BPM peut sortir à 87 (demi-tempo) : même grille, on corrige avec ×2 dans le menu BPM.
        CHECK ((result.bpm == Approx (c.bpm).margin (0.02) || (c.bpm > 160.0 && result.bpm == Approx (c.bpm / 2).margin (0.02))));
        CHECK (beatError (result.firstBeat, c.offset, c.bpm) < 0.015);
        CHECK (result.firstBeat >= 0.0);
        CHECK (result.firstBeat < 60.0 / c.bpm);
    }
}

TEST_CASE ("Analyse : basse en impulsions et charleston entre les temps (pas de 2/3 ni de ×2)", "[analyse]")
{
    for (const double tempo : { 124.0, 120.0, 98.0, 112.0 })
    {
        const auto length = (int) (60.0 * rate);
        juce::AudioBuffer<float> audio (2, length);
        audio.clear();
        auto* x = audio.getWritePointer (0);
        std::mt19937 random (3);
        std::normal_distribution<float> noise (0.0f, 1.0f);
        const auto beat = 60.0 / tempo;
        for (int k = 0; k * beat < 60.0; ++k)
        {
            const auto s = (int) (k * beat * rate);
            for (int i = 0; i < 8000 && s + i < length; ++i)
            {
                const auto t = i / rate;
                x[s + i] += 0.9f * (float) (std::sin (twoPi * (50.0 + 80.0 * std::exp (-t * 30.0)) * t) * std::exp (-t * 8.0));
                if (k % 2 == 1 && i < 6000)
                    x[s + i] += 0.3f * noise (random) * (float) std::exp (-t * 25.0);
            }
            const auto h = (int) ((k + 0.5) * beat * rate);
            for (int i = 0; i < 2000 && h + i < length; ++i)
                x[h + i] += 0.12f * noise (random) * (float) std::exp (-i / rate * 60.0);
        }
        for (int i = 0; i < length; ++i)
        {
            const auto t = i / rate;
            for (int semitones : { 0, 3, 7 })
                x[i] += 0.08f * (float) std::sin (twoPi * 220.0 * std::pow (2.0, semitones / 12.0) * t);
            x[i] += 0.25f * (float) (std::sin (twoPi * 110.0 * t) * (std::sin (twoPi * t / beat) > 0.0 ? 1.0 : 0.0));
        }
        audio.copyFrom (1, 0, audio, 0, 0, length);

        const auto result = docdj::analyzeTrack (audio, rate);
        INFO ("BPM attendu " << tempo << ", trouvé " << result.bpm);
        CHECK (result.bpm == Approx (tempo).margin (0.02));
        CHECK (beatError (result.firstBeat, 0.0, tempo) < 0.015);
    }
}

TEST_CASE ("Analyse : tonalité en notation Camelot", "[analyse][tonalite]")
{
    using docdj::analysis::keyName;
    REQUIRE (keyName (0) == juce::String::fromUTF8 ("8B · C"));
    REQUIRE (keyName (9 + 12) == juce::String::fromUTF8 ("8A · Am"));
    REQUIRE (keyName (7) == juce::String::fromUTF8 ("9B · G"));
    REQUIRE (keyName (5 + 12) == juce::String::fromUTF8 ("4A · Fm"));
    REQUIRE (keyName (-1).isEmpty());

    // La mineur : Am - F - C - G (avec la fondamentale à la basse)
    const auto aMinor = makeSong (110.0, 40.0, 0.0, { { 45, 57, 60, 64 }, { 41, 57, 60, 65 }, { 48, 55, 60, 64 }, { 43, 55, 59, 62 }, { 45, 57, 60, 64 }, { 40, 52, 59, 64 } });
    CHECK (docdj::analyzeTrack (aMinor, rate).key == juce::String::fromUTF8 ("8A · Am"));

    // Ré majeur : D - G - A - D
    const auto dMajor = makeSong (110.0, 40.0, 0.0, { { 50, 62, 66, 69 }, { 43, 59, 62, 67 }, { 45, 61, 64, 69 }, { 50, 62, 66, 69 } });
    CHECK (docdj::analyzeTrack (dMajor, rate).key == juce::String::fromUTF8 ("10B · D"));
}

TEST_CASE ("Analyse : un morceau trop court ou annulé ne donne rien", "[analyse]")
{
    juce::AudioBuffer<float> tiny (2, 1000);
    tiny.clear();
    REQUIRE_FALSE (docdj::analyzeTrack (tiny, rate).valid);

    const auto song = makeSong (120.0, 20.0, 0.0, {});
    REQUIRE_FALSE (docdj::analyzeTrack (song, rate, [] { return false; }).valid);
}
