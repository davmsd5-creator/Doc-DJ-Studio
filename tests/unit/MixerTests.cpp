// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Tests du mixer (étapes 6 et 7) : correspondances des boutons, EQ, filtre,
// volumes, crossfader, protection, casque, sans allocation.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

#include "AllocationCounter.h"
#include "AudioEngine/AudioRenderer.h"
#include "AudioEngine/TrackHandOff.h"
#include "Mixer/Mixer.h"

using docdj::ChannelParameters;
using docdj::ChannelStrip;
using docdj::CrossfaderCurve;
namespace mixing = docdj::mixing;

namespace
{
    constexpr double rate = 48000.0;

    std::vector<float> sine (double frequency, int numSamples, float level = 0.25f)
    {
        std::vector<float> x ((size_t) numSamples);

        for (int i = 0; i < numSamples; ++i)
            x[(size_t) i] = level * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * i / rate);

        return x;
    }

    double rms (const std::vector<float>& x, size_t from)
    {
        double sum = 0.0;

        for (auto i = from; i < x.size(); ++i)
            sum += (double) x[i] * x[i];

        return std::sqrt (sum / (double) (x.size() - from));
    }

    double toDb (double ratio) { return 20.0 * std::log10 (juce::jmax (1.0e-12, ratio)); }

    /** Fait passer une sinusoïde dans une voie réglée, et renvoie le changement de niveau en dB
        (mesuré après 0,5 s, quand filtres et lissages sont posés). */
    double gainThroughStrip (double frequency, const std::function<void (ChannelParameters&)>& setUp)
    {
        ChannelParameters parameters;
        setUp (parameters);

        ChannelStrip strip;
        strip.prepare (rate, 512);

        const int length = 48000;
        auto left = sine (frequency, length);
        auto right = left;
        const auto input = rms (left, 24000);

        for (int start = 0; start < length; start += 512)
            strip.process (left.data() + start, right.data() + start, juce::jmin (512, length - start), parameters);

        return toDb (rms (left, 24000) / input);
    }
}

//==============================================================================
TEST_CASE ("Les boutons du mixer donnent les bons gains", "[mixer]")
{
    REQUIRE (juce::exactlyEqual (mixing::eqGain (-1.0f), 0.0f));          // bande coupée
    REQUIRE (mixing::eqGain (0.0f) == Catch::Approx (1.0f));
    REQUIRE (toDb (mixing::eqGain (1.0f)) == Catch::Approx (6.0).margin (0.01));
    REQUIRE (toDb (mixing::eqGain (-0.5f)) == Catch::Approx (-20.0).margin (0.01));

    REQUIRE (mixing::faderGain (0.5f) == Catch::Approx (0.25f));          // -12 dB à mi-course
    REQUIRE (juce::exactlyEqual (mixing::faderGain (0.0f), 0.0f));
    REQUIRE (juce::exactlyEqual (mixing::faderGain (1.0f), 1.0f));

    float left, right;
    mixing::crossfaderGains (0.0f, CrossfaderCurve::smooth, left, right);
    REQUIRE ((juce::exactlyEqual (left, 1.0f) && juce::exactlyEqual (right, 1.0f)));   // les deux à fond au centre
    mixing::crossfaderGains (1.0f, CrossfaderCurve::smooth, left, right);
    REQUIRE (left < 1.0e-6f);
    REQUIRE (juce::exactlyEqual (right, 1.0f));
    mixing::crossfaderGains (-0.5f, CrossfaderCurve::smooth, left, right);
    REQUIRE (right == Catch::Approx (std::sqrt (0.5f)).margin (1.0e-5));    // puissance constante

    mixing::crossfaderGains (0.9f, CrossfaderCurve::scratch, left, right);
    REQUIRE (juce::exactlyEqual (left, 1.0f));                            // encore à fond
    mixing::crossfaderGains (0.975f, CrossfaderCurve::scratch, left, right);
    REQUIRE (left == Catch::Approx (0.5f).margin (1.0e-4));               // coupure franche à la fin
    mixing::crossfaderGains (1.0f, CrossfaderCurve::scratch, left, right);
    REQUIRE (juce::exactlyEqual (left, 0.0f));

    REQUIRE (juce::exactlyEqual (mixing::filterWet (0.0f), 0.0f));
    REQUIRE (juce::exactlyEqual (mixing::filterWet (0.02f), 0.0f));
    REQUIRE (juce::exactlyEqual (mixing::filterWet (-0.5f), 1.0f));
    REQUIRE (mixing::lowPassCutoff (-1.0f) == Catch::Approx (60.0f));
    REQUIRE (mixing::highPassCutoff (1.0f) == Catch::Approx (8000.0f));

    REQUIRE (juce::exactlyEqual (mixing::softLimit (0.5f), 0.5f));       // rien sous -1 dBFS
    REQUIRE (mixing::softLimit (10.0f) <= 1.0f);   // jamais au-dessus de 0 dBFS
    REQUIRE (mixing::softLimit (10.0f) > 0.99f);
    REQUIRE (mixing::softLimit (1.0f) < 1.0f);
    REQUIRE (juce::exactlyEqual (mixing::softLimit (-3.0f), -mixing::softLimit (3.0f)));
}

TEST_CASE ("Une voie au neutre ne change pas le niveau", "[mixer][eq]")
{
    for (double frequency : { 60.0, 1000.0, 8000.0 })
    {
        CAPTURE (frequency);
        REQUIRE (gainThroughStrip (frequency, [] (ChannelParameters&) {}) == Catch::Approx (0.0).margin (0.1));
    }
}

TEST_CASE ("L'EQ isolateur coupe ou monte chaque bande sans toucher les autres", "[mixer][eq]")
{
    SECTION ("Graves coupés")
    {
        REQUIRE (gainThroughStrip (60.0, [] (auto& p) { p.low = -1.0f; }) < -35.0);
        REQUIRE (gainThroughStrip (1000.0, [] (auto& p) { p.low = -1.0f; }) == Catch::Approx (0.0).margin (0.5));
        REQUIRE (gainThroughStrip (8000.0, [] (auto& p) { p.low = -1.0f; }) == Catch::Approx (0.0).margin (0.5));
    }

    SECTION ("Médiums coupés")
    {
        REQUIRE (gainThroughStrip (1000.0, [] (auto& p) { p.mid = -1.0f; }) < -25.0);
        REQUIRE (gainThroughStrip (60.0, [] (auto& p) { p.mid = -1.0f; }) == Catch::Approx (0.0).margin (0.5));
        REQUIRE (gainThroughStrip (10000.0, [] (auto& p) { p.mid = -1.0f; }) == Catch::Approx (0.0).margin (0.5));
    }

    SECTION ("Aigus coupés")
    {
        REQUIRE (gainThroughStrip (10000.0, [] (auto& p) { p.high = -1.0f; }) < -35.0);
        REQUIRE (gainThroughStrip (60.0, [] (auto& p) { p.high = -1.0f; }) == Catch::Approx (0.0).margin (0.5));
        REQUIRE (gainThroughStrip (1000.0, [] (auto& p) { p.high = -1.0f; }) == Catch::Approx (0.0).margin (0.5));
    }

    SECTION ("Graves à +6 dB")
    {
        REQUIRE (gainThroughStrip (60.0, [] (auto& p) { p.low = 1.0f; }) == Catch::Approx (6.0).margin (0.3));
    }

    SECTION ("Gain d'entrée à +6 dB")
    {
        REQUIRE (gainThroughStrip (1000.0, [] (auto& p) { p.trimDb = 6.0f; }) == Catch::Approx (6.0).margin (0.1));
    }
}

TEST_CASE ("Le filtre coupe les aigus à gauche et les graves à droite", "[mixer][filtre]")
{
    REQUIRE (gainThroughStrip (5000.0, [] (auto& p) { p.filter = -1.0f; }) < -40.0);
    REQUIRE (gainThroughStrip (40.0, [] (auto& p) { p.filter = -1.0f; }) == Catch::Approx (0.0).margin (1.0));
    REQUIRE (gainThroughStrip (100.0, [] (auto& p) { p.filter = 1.0f; }) < -40.0);
    REQUIRE (gainThroughStrip (15000.0, [] (auto& p) { p.filter = 1.0f; }) == Catch::Approx (0.0).margin (1.0));
}

//==============================================================================
namespace
{
    struct MixerRun
    {
        std::vector<float> masterLeft, phonesLeft;
    };

    /** Deck A : 440 Hz, Deck B : 660 Hz, à 0,25 chacun ; mixer réglé par setUp. */
    MixerRun runMixer (const std::function<void (docdj::MixerParameters&)>& setUp, float level = 0.25f)
    {
        docdj::Mixer mixer;
        mixer.prepare (rate, 512);
        setUp (mixer.getParameters());

        const int length = 24000;
        const auto a = sine (440.0, length, level);
        const auto b = sine (660.0, length, level);

        juce::AudioBuffer<float> decks (2 * docdj::kMaxDecks, 512);
        const std::array<bool, docdj::kMaxDecks> active { true, true, false, false };

        MixerRun run;
        run.masterLeft.resize ((size_t) length);
        run.phonesLeft.resize ((size_t) length);
        std::vector<float> masterRight (512), phonesRight (512);

        for (int start = 0; start < length; start += 512)
        {
            const auto n = juce::jmin (512, length - start);

            for (int ch = 0; ch < 2; ++ch)
            {
                std::copy_n (a.data() + start, n, decks.getWritePointer (ch));
                std::copy_n (b.data() + start, n, decks.getWritePointer (2 + ch));
            }

            mixer.process (decks, active, n, run.masterLeft.data() + start, masterRight.data(),
                           run.phonesLeft.data() + start, phonesRight.data());
        }

        return run;
    }

    /** Niveau (dB) d'une fréquence dans un signal, par corrélation. */
    double levelOf (const std::vector<float>& x, double frequency, size_t from)
    {
        double re = 0.0, im = 0.0;

        for (auto i = from; i < x.size(); ++i)
        {
            const auto phase = juce::MathConstants<double>::twoPi * frequency * (double) i / rate;
            re += x[i] * std::cos (phase);
            im += x[i] * std::sin (phase);
        }

        const auto amplitude = 2.0 * std::sqrt (re * re + im * im) / (double) (x.size() - from);
        return toDb (amplitude / 0.25);   // par rapport au niveau du deck
    }
}

TEST_CASE ("Volumes et crossfader mélangent les decks comme prévu", "[mixer][crossfader]")
{
    SECTION ("Au centre, les deux decks passent à fond")
    {
        const auto run = runMixer ([] (auto&) {});
        REQUIRE (levelOf (run.masterLeft, 440.0, 12000) == Catch::Approx (0.0).margin (0.2));
        REQUIRE (levelOf (run.masterLeft, 660.0, 12000) == Catch::Approx (0.0).margin (0.2));
    }

    SECTION ("Crossfader à gauche : seul le Deck A passe")
    {
        const auto run = runMixer ([] (auto& p) { p.crossfader = -1.0f; });
        REQUIRE (levelOf (run.masterLeft, 440.0, 12000) == Catch::Approx (0.0).margin (0.2));
        REQUIRE (levelOf (run.masterLeft, 660.0, 12000) < -60.0);
    }

    SECTION ("Volume du Deck A à mi-course : -12 dB")
    {
        const auto run = runMixer ([] (auto& p) { p.channels[0].fader = 0.5f; });
        REQUIRE (levelOf (run.masterLeft, 440.0, 12000) == Catch::Approx (-12.04).margin (0.2));
    }

    SECTION ("Voie en THRU : le crossfader ne la touche pas")
    {
        const auto run = runMixer ([] (auto& p)
        {
            p.channels[1].assign = (int) docdj::CrossfaderAssign::thru;
            p.crossfader = -1.0f;
        });
        REQUIRE (levelOf (run.masterLeft, 660.0, 12000) == Catch::Approx (0.0).margin (0.2));
    }
}

TEST_CASE ("La protection empêche la saturation du Master", "[mixer][protection]")
{
    // Deux decks presque à fond : la somme dépasserait largement 0 dBFS.
    docdj::Mixer mixer;
    mixer.prepare (rate, 512);

    juce::AudioBuffer<float> decks (2 * docdj::kMaxDecks, 512);
    const std::array<bool, docdj::kMaxDecks> active { true, true, false, false };
    std::vector<float> left (512), right (512);
    float highest = 0.0f;

    for (int block = 0; block < 40; ++block)
    {
        const auto a = sine (440.0, 512, 0.9f);

        for (int ch = 0; ch < 4; ++ch)
            std::copy_n (a.data(), 512, decks.getWritePointer (ch));

        mixer.process (decks, active, 512, left.data(), right.data(), nullptr, nullptr);

        for (auto v : left)
            highest = juce::jmax (highest, std::abs (v));
    }

    REQUIRE (highest <= 1.0f);
    REQUIRE (mixer.getMeters().limiting.load());
    REQUIRE (mixer.getMeters().masterPeakLeft.load() > 1.5f);   // le vu-mètre montre le dépassement
}

TEST_CASE ("Le casque écoute les voies en CUE avant leur volume, ou le Master", "[mixer][casque]")
{
    SECTION ("CUE sur le Deck A, volume du Deck A à zéro : on l'entend quand même au casque")
    {
        const auto run = runMixer ([] (auto& p)
        {
            p.channels[0].cue = true;
            p.channels[0].fader = 0.0f;
            p.cueMix = -1.0f;
            p.headphones = 1.0f;
        });

        REQUIRE (levelOf (run.phonesLeft, 440.0, 12000) == Catch::Approx (0.0).margin (0.2));
        REQUIRE (levelOf (run.phonesLeft, 660.0, 12000) < -60.0);    // le Deck B n'est pas en CUE
        REQUIRE (levelOf (run.masterLeft, 440.0, 12000) < -60.0);    // ni dans le Master
    }

    SECTION ("Mélange tourné vers le Master : le casque entend le Master")
    {
        const auto run = runMixer ([] (auto& p)
        {
            p.cueMix = 1.0f;
            p.headphones = 1.0f;
        });

        REQUIRE (levelOf (run.phonesLeft, 440.0, 12000) == Catch::Approx (0.0).margin (0.2));
        REQUIRE (levelOf (run.phonesLeft, 660.0, 12000) == Catch::Approx (0.0).margin (0.2));
    }
}

TEST_CASE ("Bouger un volume d'un coup ne fait pas de clic", "[mixer]")
{
    docdj::Mixer mixer;
    mixer.prepare (rate, 512);

    juce::AudioBuffer<float> decks (2 * docdj::kMaxDecks, 512);
    const std::array<bool, docdj::kMaxDecks> active { true, false, false, false };
    std::vector<float> all, left (512), right (512);

    for (int block = 0; block < 20; ++block)
    {
        // Un son constant (0,5) : sans lissage, un saut de volume ferait un saut de 0,5.
        for (int ch = 0; ch < 2; ++ch)
            juce::FloatVectorOperations::fill (decks.getWritePointer (ch), 0.5f, 512);

        if (block == 10)
            mixer.getParameters().channels[0].fader = 0.0f;   // coupé d'un coup

        mixer.process (decks, active, 512, left.data(), right.data(), nullptr, nullptr);
        all.insert (all.end(), left.begin(), left.end());
    }

    float largestJump = 0.0f;

    for (size_t i = 12000; i < all.size(); ++i)
        largestJump = juce::jmax (largestJump, std::abs (all[i] - all[i - 1]));

    REQUIRE (largestJump < 0.01f);
    REQUIRE (std::abs (all.back()) < 1.0e-6f);
}

TEST_CASE ("Le rendu complet (decks, mixer, casque) n'alloue jamais de mémoire", "[mixer][temps-reel]")
{
    docdj::AudioRenderer renderer;
    renderer.prepare (rate);
    docdj::TrackHandOff handOff (renderer);

    auto track = std::make_shared<docdj::LoadedTrack>();
    track->audio.setSize (2, 96000);
    track->audio.clear();
    track->info.sampleRate = rate;
    track->info.lengthInSamples = 96000;
    handOff.setTrack (0, track);
    handOff.setTrack (1, track);

    renderer.post (docdj::AudioCommand::forDeck (docdj::AudioCommand::Type::playPause, 0));
    renderer.post (docdj::AudioCommand::forDeck (docdj::AudioCommand::Type::playPause, 1));

    std::vector<std::vector<float>> buffers (4, std::vector<float> (1024, 0.0f));
    float* outputs[] = { buffers[0].data(), buffers[1].data(), buffers[2].data(), buffers[3].data() };
    auto& parameters = renderer.getMixerParameters();

    std::size_t allocations = 0;

    {
        const docdj::test::ScopedAllocationCounter counter;

        for (int block = 0; block < 200; ++block)
        {
            parameters.crossfader = (float) std::sin (block * 0.1);
            parameters.channels[0].filter = (float) std::sin (block * 0.07);
            parameters.channels[1].low = (float) std::cos (block * 0.05);
            parameters.channels[0].cue = (block / 20) % 2 == 0;
            renderer.render (outputs, 4, 1024);
        }

        allocations = counter.count();
    }

    REQUIRE (allocations == 0);
}
