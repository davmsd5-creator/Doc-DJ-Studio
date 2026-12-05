// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Tests du moteur audio sans carte son : on appelle le rendu directement
// et on vérifie le son produit, échantillon par échantillon.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>

#include "AllocationCounter.h"
#include "AudioEngine/AudioRenderer.h"
#include "AudioEngine/AudioStatus.h"
#include "AudioEngine/TestToneGenerator.h"
#include "Core/SpscQueue.h"
#include "Core/Text.h"

using docdj::AudioCommand;
using docdj::AudioRenderer;
using docdj::TestToneGenerator;

namespace
{
    struct Stereo
    {
        std::vector<float> left, right;

        void append (const Stereo& other)
        {
            left.insert (left.end(), other.left.begin(), other.left.end());
            right.insert (right.end(), other.right.begin(), other.right.end());
        }
    };

    /** Rend numSamples échantillons de son de test, par blocs dont les tailles se suivent en boucle. */
    Stereo renderTone (TestToneGenerator& tone, int numSamples, const std::vector<int>& blockSizes)
    {
        Stereo out;
        out.left.assign ((size_t) numSamples, 0.0f);
        out.right.assign ((size_t) numSamples, 0.0f);

        int done = 0;
        size_t blockIndex = 0;

        while (done < numSamples)
        {
            const auto size = juce::jmin (blockSizes[blockIndex++ % blockSizes.size()], numSamples - done);
            float* channels[] = { out.left.data() + done, out.right.data() + done };
            tone.addTo (channels, 2, size);
            done += size;
        }

        return out;
    }

    /** Rend numSamples échantillons sur numChannels canaux, par blocs de blockSize. */
    std::vector<std::vector<float>> renderOutputs (AudioRenderer& renderer, int numChannels, int numSamples, int blockSize)
    {
        std::vector<std::vector<float>> outputs ((size_t) numChannels, std::vector<float> ((size_t) numSamples, 0.7f));
        std::vector<float*> pointers ((size_t) numChannels);

        for (int done = 0; done < numSamples; done += blockSize)
        {
            const auto size = juce::jmin (blockSize, numSamples - done);

            for (size_t c = 0; c < outputs.size(); ++c)
                pointers[c] = outputs[c].data() + done;

            renderer.render (pointers.data(), numChannels, size);
        }

        return outputs;
    }

    float peak (const std::vector<float>& samples, size_t from, size_t to)
    {
        float result = 0.0f;

        for (auto i = from; i < to; ++i)
            result = juce::jmax (result, std::abs (samples[i]));

        return result;
    }

    /** Le silence doit être exactement zéro (pas seulement « presque »). */
    bool isSilent (float value)
    {
        return juce::exactlyEqual (value, 0.0f);
    }

    float largestJump (const std::vector<float>& samples)
    {
        float result = 0.0f;

        for (size_t i = 1; i < samples.size(); ++i)
            result = juce::jmax (result, std::abs (samples[i] - samples[i - 1]));

        return result;
    }

    int risingZeroCrossings (const std::vector<float>& samples, size_t from, size_t to)
    {
        int count = 0;

        for (auto i = from + 1; i < to; ++i)
            if (samples[i - 1] < 0.0f && samples[i] >= 0.0f)
                ++count;

        return count;
    }
}

//==============================================================================
TEST_CASE ("La file sans verrou garde l'ordre et refuse quand elle est pleine", "[audio][file]")
{
    docdj::SpscQueue<int, 8> queue;
    int value = 0;

    REQUIRE_FALSE (queue.pop (value));

    for (int i = 1; i <= 8; ++i)
        REQUIRE (queue.push (i));

    REQUIRE_FALSE (queue.push (9));   // pleine : refusée, rien n'est écrasé

    for (int i = 1; i <= 8; ++i)
    {
        REQUIRE (queue.pop (value));
        REQUIRE (value == i);
    }

    REQUIRE_FALSE (queue.pop (value));

    // Beaucoup de tours complets : les compteurs passent la fin du tableau sans perdre l'ordre.
    int next = 0, expected = 0;

    for (int round = 0; round < 1000; ++round)
    {
        for (int i = 0; i < 5; ++i)
            REQUIRE (queue.push (next++));

        for (int i = 0; i < 5; ++i)
        {
            REQUIRE (queue.pop (value));
            REQUIRE (value == expected++);
        }
    }
}

TEST_CASE ("La file sans verrou fonctionne avec un écrivain et un lecteur en même temps", "[audio][file]")
{
    constexpr std::uint32_t total = 200000;
    docdj::SpscQueue<std::uint32_t, 64> queue;

    std::thread writer ([&queue]
    {
        for (std::uint32_t i = 0; i < total; ++i)
            while (! queue.push (i))
                std::this_thread::yield();
    });

    std::uint32_t expected = 0;
    bool inOrder = true;

    while (expected < total)
    {
        std::uint32_t value = 0;

        if (queue.pop (value))
        {
            inOrder = inOrder && (value == expected);
            ++expected;
        }
        else
        {
            std::this_thread::yield();
        }
    }

    writer.join();

    REQUIRE (inOrder);
    REQUIRE (expected == total);
}

//==============================================================================
TEST_CASE ("Le son de test monte, tient -18 dBFS à 440 Hz, puis s'arrête sans clic", "[audio][son-de-test]")
{
    const auto sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    CAPTURE (sampleRate);

    const auto level = TestToneGenerator::peakLevel();
    const auto fadeLength = (size_t) (TestToneGenerator::fadeSeconds * sampleRate);
    const auto oneSecond = (int) sampleRate;

    REQUIRE (level == Catch::Approx (0.125893).epsilon (0.0001));

    TestToneGenerator tone;
    tone.prepare (sampleRate);
    REQUIRE_FALSE (tone.isAudible());

    tone.setEnabled (true);
    const auto on = renderTone (tone, oneSecond + (int) fadeLength, { 512 });

    // Fondu d'entrée : on part de zéro, sans saut.
    REQUIRE (std::abs (on.left[0]) < 1.0e-6f);
    REQUIRE (peak (on.left, 0, fadeLength / 4) < level * 0.3f);

    // Après le fondu : le bon niveau et la bonne fréquence.
    REQUIRE (peak (on.left, fadeLength, on.left.size()) == Catch::Approx (level).epsilon (0.002));
    const auto cycles = risingZeroCrossings (on.left, fadeLength, fadeLength + (size_t) oneSecond);
    REQUIRE (std::abs (cycles - 440) <= 1);

    // Les deux canaux sont identiques.
    REQUIRE (on.left == on.right);

    // Arrêt : fondu de sortie, puis silence exact.
    tone.setEnabled (false);
    const auto off = renderTone (tone, oneSecond / 10, { 512 });

    for (auto i = fadeLength; i < off.left.size(); ++i)
        REQUIRE (isSilent (off.left[i]));

    REQUIRE_FALSE (tone.isAudible());

    // Aucun clic : d'un échantillon au suivant, le son ne saute jamais plus qu'une sinusoïde normale.
    Stereo all = on;
    all.append (off);
    const auto maxNormalStep = level * (float) (juce::MathConstants<double>::twoPi * TestToneGenerator::frequencyHz / sampleRate);
    REQUIRE (largestJump (all.left) < maxNormalStep * 1.1f);
}

TEST_CASE ("Le son de test est le même quelle que soit la taille des blocs", "[audio][son-de-test]")
{
    TestToneGenerator oneBlock, manyBlocks;
    oneBlock.prepare (48000.0);
    manyBlocks.prepare (48000.0);

    oneBlock.setEnabled (true);
    manyBlocks.setEnabled (true);
    auto expected = renderTone (oneBlock, 12000, { 12000 });
    auto actual = renderTone (manyBlocks, 12000, { 1, 3, 64, 127, 512, 1024, 7 });

    oneBlock.setEnabled (false);
    manyBlocks.setEnabled (false);
    expected.append (renderTone (oneBlock, 4800, { 4800 }));
    actual.append (renderTone (manyBlocks, 4800, { 5, 480, 33 }));

    REQUIRE (actual.left == expected.left);
    REQUIRE (actual.right == expected.right);
}

//==============================================================================
TEST_CASE ("Le rendu audio applique les commandes et remet les sorties à zéro", "[audio][rendu]")
{
    AudioRenderer renderer;
    renderer.prepare (48000.0);

    SECTION ("Au départ : silence sur toutes les sorties, même si elles contenaient autre chose")
    {
        const auto outputs = renderOutputs (renderer, 4, 1024, 256);

        for (const auto& channel : outputs)
            REQUIRE (isSilent (peak (channel, 0, channel.size())));

        REQUIRE_FALSE (renderer.isTestToneAudible());
    }

    SECTION ("Le son de test va sur la sortie Master (canaux 1 et 2) seulement")
    {
        REQUIRE (renderer.post (AudioCommand::testTone (true)));
        const auto outputs = renderOutputs (renderer, 4, 48000, 480);

        REQUIRE (renderer.isTestToneAudible());
        REQUIRE (peak (outputs[0], 4800, 48000) == Catch::Approx (TestToneGenerator::peakLevel()).epsilon (0.002));
        REQUIRE (outputs[0] == outputs[1]);
        REQUIRE (isSilent (peak (outputs[2], 0, 48000)));
        REQUIRE (isSilent (peak (outputs[3], 0, 48000)));

        REQUIRE (renderer.post (AudioCommand::testTone (false)));
        const auto after = renderOutputs (renderer, 2, 4800, 480);

        REQUIRE_FALSE (renderer.isTestToneAudible());
        REQUIRE (isSilent (peak (after[0], 480, 4800)));   // silence après le fondu de 10 ms
    }

    SECTION ("Une sortie qui redémarre repart en silence et le signale")
    {
        REQUIRE (renderer.post (AudioCommand::testTone (true)));
        renderOutputs (renderer, 2, 4800, 480);
        REQUIRE (renderer.isTestToneAudible());

        const auto restartsBefore = renderer.getRestartCount();
        renderer.prepare (44100.0);   // comme un changement de sortie ou de fréquence dans Settings

        REQUIRE (renderer.getRestartCount() == restartsBefore + 1);
        REQUIRE_FALSE (renderer.isTestToneAudible());

        const auto outputs = renderOutputs (renderer, 2, 4410, 441);
        REQUIRE (isSilent (peak (outputs[0], 0, 4410)));

        // Relancé à la main, le son reprend avec un fondu, sans clic.
        REQUIRE (renderer.post (AudioCommand::testTone (true)));
        const auto again = renderOutputs (renderer, 2, 4410, 441);
        REQUIRE (std::abs (again[0][0]) < 1.0e-6f);
        REQUIRE (peak (again[0], 441, 4410) == Catch::Approx (TestToneGenerator::peakLevel()).epsilon (0.002));
    }

    SECTION ("Un canal absent (pointeur nul) ne fait pas planter le rendu")
    {
        REQUIRE (renderer.post (AudioCommand::testTone (true)));
        std::vector<float> left (256, 0.0f);
        float* outputs[] = { left.data(), nullptr };

        renderer.render (outputs, 2, 256);
        REQUIRE (peak (left, 0, left.size()) > 0.0f);
    }
}

TEST_CASE ("Le rendu audio n'alloue jamais de mémoire", "[audio][temps-reel]")
{
    // Le compteur marche bien : une allocation directe est vue.
    {
        const docdj::test::ScopedAllocationCounter counter;
        void* memory = ::operator new (64);
        ::operator delete (memory);
        REQUIRE (counter.count() == 1);
    }

    AudioRenderer renderer;
    renderer.prepare (48000.0);

    std::vector<std::vector<float>> buffers (4, std::vector<float> (512, 0.0f));
    float* outputs[] = { buffers[0].data(), buffers[1].data(), buffers[2].data(), buffers[3].data() };

    std::size_t allocations = 0;

    {
        const docdj::test::ScopedAllocationCounter counter;

        // 2000 blocs avec des tailles qui changent, le son de test allumé puis éteint 10 fois.
        for (int block = 0; block < 2000; ++block)
        {
            if (block % 100 == 0)
                renderer.post (AudioCommand::testTone ((block / 100) % 2 == 0));

            renderer.render (outputs, 4, (block % 7 == 0) ? 64 : 512);
        }

        allocations = counter.count();
    }

    REQUIRE (allocations == 0);
}

TEST_CASE ("La file de commandes refuse proprement quand elle est pleine", "[audio][rendu]")
{
    AudioRenderer renderer;
    renderer.prepare (48000.0);

    for (size_t i = 0; i < AudioRenderer::commandQueueSize; ++i)
        REQUIRE (renderer.post (AudioCommand::testTone ((i % 2) == 0)));

    REQUIRE_FALSE (renderer.post (AudioCommand::testTone (true)));

    // Le thread audio vide la file au bloc suivant ; la dernière commande (arrêt) gagne.
    renderOutputs (renderer, 2, 4800, 480);
    REQUIRE_FALSE (renderer.isTestToneAudible());
    REQUIRE (renderer.post (AudioCommand::testTone (true)));
}

//==============================================================================
TEST_CASE ("L'état de la sortie audio s'affiche en français", "[audio][etat]")
{
    using docdj::fr;

    REQUIRE (docdj::formatSampleRate (48000.0) == "48 kHz");
    REQUIRE (docdj::formatSampleRate (44100.0) == "44,1 kHz");
    REQUIRE (docdj::formatSampleRate (88200.0) == "88,2 kHz");
    REQUIRE (docdj::formatSampleRate (96000.0) == "96 kHz");
    REQUIRE (docdj::formatMilliseconds (512, 48000.0) == "10,7 ms");
    REQUIRE (docdj::formatMilliseconds (441, 44100.0) == "10,0 ms");

    docdj::AudioStatus status;
    REQUIRE (docdj::formatAudioStatus (status) == fr ("Audio : aucune sortie (voir Settings)"));

    status.openError = "No such device";
    REQUIRE (docdj::formatAudioStatus (status) == fr ("Audio : sortie impossible à ouvrir (voir Settings)"));
    REQUIRE (docdj::describeAudioStatus (status).contains ("No such device"));

    status = {};
    status.isOpen = true;
    status.isRunning = true;
    status.driverName = "CoreAudio";
    status.deviceName = "DDJ-FLX10";
    status.sampleRate = 48000.0;
    status.bufferSizeSamples = 256;
    status.outputLatencySamples = 320;
    status.xrunCount = 0;
    status.cpuLoad = 0.004;

    REQUIRE (docdj::formatAudioStatus (status)
             == fr ("Audio : DDJ-FLX10 · 48 kHz · 256 éch. · latence 6,7 ms · CPU < 1 % · 0 décrochage"));

    const auto details = docdj::describeAudioStatus (status);
    REQUIRE (details.contains ("Pilote : CoreAudio"));
    REQUIRE (details.contains (fr ("Tampon : 256 échantillons (5,3 ms)")));
    REQUIRE (details.contains (fr ("Décrochages : 0")));

    status.cpuLoad = 0.123;
    status.xrunCount = 3;
    status.testToneAudible = true;
    REQUIRE (docdj::formatAudioStatus (status).endsWith (fr ("CPU 12 % · 3 décrochages · son de test en cours")));

    status.xrunCount = -1;   // pilote qui ne compte pas les décrochages
    REQUIRE_FALSE (docdj::formatAudioStatus (status).contains (fr ("décrochage")));
    REQUIRE (docdj::describeAudioStatus (status).contains (fr ("non signalés")));

    status.isRunning = false;
    REQUIRE (docdj::formatAudioStatus (status).endsWith (fr ("à l'arrêt")));
}
