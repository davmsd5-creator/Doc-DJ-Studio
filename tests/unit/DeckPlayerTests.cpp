// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Tests de la lecture des decks (étape 5), calculée hors ligne.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <functional>
#include <vector>

#include "AllocationCounter.h"
#include "AudioEngine/AudioRenderer.h"
#include "AudioEngine/TrackHandOff.h"
#include "DeckEngine/DeckPlayer.h"

using docdj::AudioCommand;
using docdj::DeckPlayer;
using docdj::LoadedTrack;

namespace
{
    std::shared_ptr<LoadedTrack> makeTrack (int numSamples, double sampleRate, const std::function<float (int channel, int index)>& signal)
    {
        auto track = std::make_shared<LoadedTrack>();
        track->audio.setSize (2, numSamples);

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < numSamples; ++i)
                track->audio.setSample (channel, i, signal (channel, i));

        track->info.sampleRate = sampleRate;
        track->info.sourceChannels = 2;
        track->info.lengthInSamples = numSamples;
        track->info.title = "Test";
        track->info.formatLabel = "WAV";
        return track;
    }

    std::shared_ptr<LoadedTrack> makeSine (double seconds, double sampleRate, double frequency, float level = 0.5f)
    {
        return makeTrack ((int) (seconds * sampleRate), sampleRate, [=] (int, int i)
        {
            return level * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * i / sampleRate);
        });
    }

    struct Output
    {
        std::vector<float> left, right;
    };

    Output render (DeckPlayer& player, int numSamples, int blockSize = 256)
    {
        Output out;
        out.left.resize ((size_t) numSamples);
        out.right.resize ((size_t) numSamples);

        for (int start = 0; start < numSamples; start += blockSize)
        {
            const auto n = juce::jmin (blockSize, numSamples - start);
            player.render (out.left.data() + start, out.right.data() + start, n);
        }

        return out;
    }

    float peak (const std::vector<float>& x, size_t from, size_t to)
    {
        float result = 0.0f;

        for (auto i = from; i < juce::jmin (to, x.size()); ++i)
            result = juce::jmax (result, std::abs (x[i]));

        return result;
    }

    float largestJump (const std::vector<float>& x)
    {
        float result = 0.0f;

        for (size_t i = 1; i < x.size(); ++i)
            result = juce::jmax (result, std::abs (x[i] - x[i - 1]));

        return result;
    }

    int risingZeroCrossings (const std::vector<float>& x, size_t from, size_t to)
    {
        int count = 0;

        for (auto i = from + 1; i < juce::jmin (to, x.size()); ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f)
                ++count;

        return count;
    }
}

//==============================================================================
TEST_CASE ("À la même fréquence, le deck rend le morceau à l'identique", "[lecture]")
{
    // Gauche et droite différentes : on vérifie aussi l'ordre des canaux.
    const auto track = makeTrack (20000, 44100.0, [] (int channel, int i)
    {
        return (channel == 0 ? 1.0f : -0.5f) * (float) ((i % 1000) - 500) / 1000.0f;
    });

    DeckPlayer player;
    player.prepare (44100.0);
    player.setTrack (track.get());
    player.setPlaying (true);

    const auto out = render (player, 10000);

    // Après le fondu de départ (4 ms), chaque échantillon est exactement celui du fichier.
    for (int i = 200; i < 10000; ++i)
    {
        REQUIRE (juce::exactlyEqual (out.left[(size_t) i], track->audio.getSample (0, i)));
        REQUIRE (juce::exactlyEqual (out.right[(size_t) i], track->audio.getSample (1, i)));
    }

    // Le départ se fait en fondu : on part de presque rien.
    REQUIRE (std::abs (out.left[0]) < 0.01f);
    REQUIRE (player.getPosition() == Catch::Approx (10000.0));
}

TEST_CASE ("Un morceau à 44,1 kHz garde sa note sur une carte à 48 kHz", "[lecture]")
{
    const auto track = makeSine (2.0, 44100.0, 440.0);

    DeckPlayer player;
    player.prepare (48000.0);
    player.setTrack (track.get());
    player.setPlaying (true);

    const auto out = render (player, 48000 + 2000);

    const auto cycles = risingZeroCrossings (out.left, 1000, 1000 + 48000);
    REQUIRE (std::abs (cycles - 440) <= 1);
    REQUIRE (peak (out.left, 1000, 49000) == Catch::Approx (0.5).margin (0.002));

    // 1 s de sortie à 48 kHz = 1 s de morceau à 44,1 kHz.
    REQUIRE (player.getPosition() == Catch::Approx (50000.0 * 44100.0 / 48000.0).margin (1.0));
}

TEST_CASE ("Pause puis reprise : on repart d'où on s'est arrêté, sans clic", "[lecture]")
{
    const auto track = makeSine (3.0, 48000.0, 440.0);

    DeckPlayer player;
    player.prepare (48000.0);
    player.setTrack (track.get());
    player.setPlaying (true);

    auto all = render (player, 24000);
    player.playPause();   // pause
    const auto paused = render (player, 4800);
    const auto stoppedAt = player.getPosition();

    REQUIRE_FALSE (player.isPlaying());
    REQUIRE (juce::exactlyEqual (peak (paused.left, 400, paused.left.size()), 0.0f));   // silence après le fondu de 4 ms

    // À l'arrêt, la position ne bouge plus.
    render (player, 4800);
    REQUIRE (juce::exactlyEqual (player.getPosition(), stoppedAt));

    player.playPause();   // reprise
    const auto resumed = render (player, 4800);
    REQUIRE (player.isPlaying());
    REQUIRE (player.getPosition() == Catch::Approx (stoppedAt + 4800.0));

    all.left.insert (all.left.end(), paused.left.begin(), paused.left.end());
    all.left.insert (all.left.end(), resumed.left.begin(), resumed.left.end());

    // Le plus grand saut reste celui d'une sinusoïde normale : pas de clic.
    const auto normalStep = 0.5f * (float) (juce::MathConstants<double>::twoPi * 440.0 / 48000.0);
    REQUIRE (largestJump (all.left) < normalStep * 1.2f);
}

TEST_CASE ("Le bouton CUE se comporte comme sur une platine", "[lecture][cue]")
{
    const auto track = makeSine (10.0, 48000.0, 440.0);

    DeckPlayer player;
    player.prepare (48000.0);
    player.setTrack (track.get());

    SECTION ("À l'arrêt : CUE tenu fait écouter, relâché revient au point CUE")
    {
        player.cueDown();
        REQUIRE (player.isPlaying());
        const auto heard = render (player, 4800);
        REQUIRE (peak (heard.left, 400, 4800) > 0.4f);

        player.cueUp();
        REQUIRE_FALSE (player.isPlaying());
        REQUIRE (juce::exactlyEqual (player.getPosition(), 0.0));
    }

    SECTION ("À l'arrêt ailleurs : CUE pose le nouveau point CUE")
    {
        player.seek (48000.0);
        player.cueDown();
        player.cueUp();
        REQUIRE (juce::exactlyEqual (player.getCuePoint(), 48000.0));
        REQUIRE (juce::exactlyEqual (player.getPosition(), 48000.0));
    }

    SECTION ("En lecture : CUE revient au point CUE et met en pause")
    {
        player.setPlaying (true);
        render (player, 48000);
        player.cueDown();
        player.cueUp();

        REQUIRE_FALSE (player.isPlaying());
        REQUIRE (juce::exactlyEqual (player.getPosition(), 0.0));
    }

    SECTION ("CUE tenu puis PLAY : la lecture continue quand on lâche CUE")
    {
        player.cueDown();
        render (player, 4800);
        player.setPlaying (true);
        player.cueUp();
        render (player, 4800);

        REQUIRE (player.isPlaying());
        REQUIRE (player.getPosition() > 9000.0);
    }
}

TEST_CASE ("Un saut en pleine lecture se fait en fondu enchaîné, sans clic", "[lecture]")
{
    const auto track = makeSine (10.0, 48000.0, 440.0);

    DeckPlayer player;
    player.prepare (48000.0);
    player.setTrack (track.get());
    player.setPlaying (true);

    auto all = render (player, 4800);

    for (double target : { 123457.3, 7000.0, 300000.9 })
    {
        player.seek (target);
        const auto next = render (player, 4800);
        all.left.insert (all.left.end(), next.left.begin(), next.left.end());
    }

    // Pendant le fondu, les deux positions s'additionnent : on autorise un peu plus
    // qu'une sinusoïde normale, mais rien qui ressemble à un clic (saut de 0,5 ou plus).
    REQUIRE (largestJump (all.left) < 0.05f);
}

TEST_CASE ("À la fin du morceau, le deck s'arrête", "[lecture]")
{
    const auto track = makeSine (1.0, 48000.0, 440.0);

    DeckPlayer player;
    player.prepare (48000.0);
    player.setTrack (track.get());
    player.seek (47000.0);
    player.setPlaying (true);

    const auto out = render (player, 4800);

    REQUIRE_FALSE (player.isPlaying());
    REQUIRE (juce::exactlyEqual (player.getPosition(), 48000.0));
    REQUIRE (juce::exactlyEqual (peak (out.left, 1100, 4800), 0.0f));

    // PLAY à la fin ne relance rien.
    player.setPlaying (true);
    REQUIRE_FALSE (player.isPlaying());
}

TEST_CASE ("Sans morceau, le deck reste silencieux et ignore les commandes", "[lecture]")
{
    DeckPlayer player;
    player.prepare (48000.0);
    player.playPause();
    player.cueDown();
    player.seek (1000.0);

    const auto out = render (player, 1024);
    REQUIRE_FALSE (player.isPlaying());
    REQUIRE (juce::exactlyEqual (peak (out.left, 0, out.left.size()), 0.0f));
}

//==============================================================================
TEST_CASE ("Un morceau remplacé n'est libéré qu'une fois que le thread audio ne le lit plus", "[lecture][memoire]")
{
    docdj::AudioRenderer renderer;
    renderer.prepare (48000.0);
    docdj::TrackHandOff handOff (renderer);

    auto first = makeSine (1.0, 48000.0, 440.0);
    auto second = makeSine (1.0, 48000.0, 220.0);

    std::vector<float> left (512), right (512);
    float* outputs[] = { left.data(), right.data() };

    handOff.setTrack (0, first);
    renderer.render (outputs, 2, 512);
    handOff.update();
    REQUIRE (renderer.getAppliedTrackNumber() == handOff.getNumber (0));

    handOff.setTrack (0, second);
    REQUIRE (handOff.getTrack (0) == second);

    // Le thread audio n'a pas encore vu le changement : le premier morceau doit rester en vie.
    handOff.update();
    REQUIRE (handOff.getNumWaitingForRelease() == 1);
    REQUIRE (first.use_count() == 2);

    renderer.render (outputs, 2, 512);
    handOff.update();
    REQUIRE (handOff.getNumWaitingForRelease() == 0);
    REQUIRE (first.use_count() == 1);   // plus que le test qui le tient

    // Vider le deck : même règle.
    handOff.setTrack (0, nullptr);
    renderer.render (outputs, 2, 512);
    handOff.update();
    REQUIRE (second.use_count() == 1);
}

TEST_CASE ("Le rendu suit les commandes des decks et publie leur position", "[lecture]")
{
    docdj::AudioRenderer renderer;
    renderer.prepare (48000.0);
    docdj::TrackHandOff handOff (renderer);

    const auto track = makeSine (5.0, 48000.0, 440.0);
    handOff.setTrack (1, track);
    renderer.post (AudioCommand::forDeck (AudioCommand::Type::playPause, 1));

    std::vector<float> left (480), right (480);
    float* outputs[] = { left.data(), right.data() };

    for (int block = 0; block < 100; ++block)
        renderer.render (outputs, 2, 480);

    const auto& feedback = renderer.getDeckFeedback (1);
    REQUIRE (feedback.playing.load());
    REQUIRE (feedback.position.load() == Catch::Approx (48000.0));
    REQUIRE (feedback.trackNumber.load() == handOff.getNumber (1));
    REQUIRE (peak (left, 0, left.size()) == Catch::Approx (0.5).margin (0.01));

    // Le deck A, vide, ne bouge pas.
    REQUIRE_FALSE (renderer.getDeckFeedback (0).playing.load());
}

TEST_CASE ("Le rendu de deux decks en lecture n'alloue jamais de mémoire", "[lecture][temps-reel]")
{
    docdj::AudioRenderer renderer;
    renderer.prepare (44100.0);
    docdj::TrackHandOff handOff (renderer);

    const auto a = makeSine (10.0, 44100.0, 440.0);
    const auto b = makeSine (10.0, 48000.0, 330.0);
    handOff.setTrack (0, a);
    handOff.setTrack (1, b);

    std::vector<std::vector<float>> buffers (2, std::vector<float> (2048, 0.0f));
    float* outputs[] = { buffers[0].data(), buffers[1].data() };

    renderer.post (AudioCommand::forDeck (AudioCommand::Type::playPause, 0));
    renderer.post (AudioCommand::forDeck (AudioCommand::Type::playPause, 1));

    std::size_t allocations = 0;

    {
        const docdj::test::ScopedAllocationCounter counter;

        for (int block = 0; block < 400; ++block)
        {
            if (block % 50 == 0)
                renderer.post (AudioCommand::forDeck (AudioCommand::Type::seek, block % 2, 1000.0 * block));

            if (block % 70 == 0)
                renderer.post (AudioCommand::forDeck (AudioCommand::Type::cueDown, 1));

            if (block % 70 == 5)
                renderer.post (AudioCommand::forDeck (AudioCommand::Type::cueUp, 1));

            renderer.render (outputs, 2, (block % 3 == 0) ? 2048 : 256);   // blocs plus grands que 512 compris
        }

        allocations = counter.count();
    }

    REQUIRE (allocations == 0);
}
