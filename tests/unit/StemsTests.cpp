// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Etapes 14 a 16 : STFT, decoupage MDX, separation (si les modeles sont la),
// cache des stems, lecture des 4 stems dans le deck.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <random>

#include "AllocationCounter.h"
#include "DeckEngine/DeckPlayer.h"
#include "StemsEngine/DrumSplitter.h"
#include "StemsEngine/Roformer.h"
#include "StemsEngine/StemSeparator.h"
#include "StemsEngine/StemsService.h"

using Catch::Approx;
using docdj::MdxModel;

namespace
{
    constexpr double rate = 44100.0;
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    juce::AudioBuffer<float> sines (std::initializer_list<double> frequencies, double seconds, float level = 0.2f)
    {
        juce::AudioBuffer<float> b (2, (int) (seconds * rate));
        b.clear();
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (auto f : frequencies)
            {
                const auto v = level * (float) std::sin (twoPi * f * i / rate);
                b.addSample (0, i, v);
                b.addSample (1, i, v * 0.8f);
            }
        return b;
    }

    double maxDifference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, float scaleB = 1.0f, int skip = 0)
    {
        double worst = 0.0;
        for (int c = 0; c < 2; ++c)
            for (int i = skip; i < juce::jmin (a.getNumSamples(), b.getNumSamples()) - skip; ++i)
                worst = juce::jmax (worst, (double) std::abs (a.getSample (c, i) - scaleB * b.getSample (c, i)));
        return worst;
    }

    /** Un « modèle » qui rend son entrée : vérifie le découpage, la STFT et le recollage. */
    struct PassThrough final : docdj::MdxSeparator
    {
        PassThrough() : MdxSeparator ({}) {}
        bool runModel (const MdxModel&, std::vector<float>&, juce::String&) override { return true; }
        using MdxSeparator::separateOne;
    };

    /** Séparateur de test : « voix » = la moitié du mélange, rien pour la batterie et la basse. */
    struct HalfVocals final : docdj::ISeparator
    {
        bool separate (const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& vocals, juce::AudioBuffer<float>& drums,
                       juce::AudioBuffer<float>& bass, const std::function<bool (float)>& progress, juce::String&) override
        {
            vocals.makeCopyOf (mix);
            vocals.applyGain (0.5f);
            drums.setSize (2, mix.getNumSamples());
            drums.clear();
            bass.setSize (2, mix.getNumSamples());
            bass.clear();
            return ! progress || progress (1.0f);
        }
    };

    struct TempFolder
    {
        juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("docdj-stems-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        TempFolder() { folder.createDirectory(); }
        ~TempFolder() { folder.deleteRecursively(); }
    };
}

TEST_CASE ("STFT : aller-retour à l'identique (tailles 4096, 6144 et 16384)", "[stems]")
{
    std::mt19937 random (1);
    std::uniform_real_distribution<float> noise (-0.5f, 0.5f);
    std::vector<float> signal (60000);
    for (auto& v : signal)
        v = noise (random);

    for (const int size : { 4096, 6144, 16384 })
    {
        const docdj::Stft stft (size);
        std::vector<std::complex<float>> spectrum;
        int frames = 0;
        stft.forward (signal.data(), (int) signal.size(), spectrum, frames);
        REQUIRE (frames == (int) signal.size() / MdxModel::hop + 1);

        std::vector<float> back (signal.size());
        stft.inverse (spectrum, frames, back.data(), (int) back.size());
        double worst = 0.0;
        for (size_t i = 0; i < signal.size(); ++i)
            worst = juce::jmax (worst, (double) std::abs (signal[i] - back[i]));
        CHECK (worst < 1.0e-4);
    }
}

TEST_CASE ("Séparation : découpage en tranches et recollage sans trace (modèle neutre)", "[stems]")
{
    const auto mix = sines ({ 220.0, 1000.0, 4000.0 }, 30.0);   // 30 s : plusieurs tranches
    PassThrough separator;
    juce::String error;
    for (const auto& model : MdxModel::all())
    {
        juce::AudioBuffer<float> out;
        REQUIRE (separator.separateOne (model, mix, out, {}, error));
        REQUIRE (out.getNumSamples() == mix.getNumSamples());
        // Sortie = entrée × compensation du modèle, au même endroit, y compris dans les tranches qui
        // se recouvrent (fondu de Hann) et avec le débruitage (f(x) − f(−x)) / 2. Seuls le tout début
        // et la toute fin, où le son démarre et s'arrête d'un coup, sont laissés de côté (0,5 s).
        CHECK (maxDifference (out, mix, model.compensate, (int) (0.5 * rate)) < 2.0e-3);
    }
}

TEST_CASE ("Séparation MDX-Net réelle (si les modèles sont installés)", "[stems][modeles]")
{
    auto folder = juce::File (juce::SystemStats::getEnvironmentVariable ("DOCDJ_MODELS_DIR", {}));
    bool installed = folder.isDirectory();
    for (const auto& model : MdxModel::all())
        installed = installed && MdxModel::isValidFile (model, folder.getChildFile (model.fileName));
    if (! installed || docdj::MdxSeparator::findOnnxRuntime() == juce::File())
        SKIP ("Modèles MDX-Net absents (DOCDJ_MODELS_DIR) : test fait à la main avant chaque version.");

    // Mélange de synthèse : batterie, basse, voix (harmoniques et formants), accords.
    const int n = (int) (24.0 * rate);
    std::vector<float> drums ((size_t) n), bass ((size_t) n), voice ((size_t) n), chords ((size_t) n);
    std::mt19937 random (0);
    std::normal_distribution<float> noise (0.0f, 1.0f);
    const auto beat = 0.6;
    for (int k = 0; k * beat < 24.0; ++k)
    {
        const auto s = (int) (k * beat * rate);
        for (int i = 0; i < 8000 && s + i < n; ++i)
        {
            const auto t = i / rate;
            drums[(size_t) (s + i)] += 0.8f * (float) (std::sin (twoPi * (50.0 + 80.0 * std::exp (-t * 30.0)) * t) * std::exp (-t * 9.0));
            if (k % 2 == 1 && i < 7000)
                drums[(size_t) (s + i)] += 0.3f * noise (random) * (float) std::exp (-t * 20.0);
        }
        const int notes[] = { 45, 45, 48, 43 };
        const auto f = 440.0 * std::pow (2.0, (notes[(k / 4) % 4] - 69) / 12.0);
        for (int i = 0; i < (int) (beat * rate * 0.9) && s + i < n; ++i)
        {
            const auto t = i / rate;
            bass[(size_t) (s + i)] += 0.35f * (float) (std::sin (twoPi * f * t) * juce::jmin (1.0, t * 50.0) * std::exp (-t * 1.5));
        }
    }
    double phase = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const auto t = i / rate;
        const auto f0 = 220.0 * std::pow (2.0, std::round (3.0 * std::sin (twoPi * t / 4.0)) / 12.0) * (1.0 + 0.01 * std::sin (twoPi * 5.5 * t));
        phase += twoPi * f0 / rate;
        double v = 0.0;
        for (int h = 1; h < 25; ++h)
        {
            const auto fh = h * f0;
            const auto g = std::exp (-std::pow ((fh - 700.0) / 300.0, 2.0)) + 0.6 * std::exp (-std::pow ((fh - 1200.0) / 400.0, 2.0))
                           + 0.3 * std::exp (-std::pow ((fh - 2600.0) / 500.0, 2.0));
            v += g * std::sin (h * phase) / std::pow (h, 0.3);
        }
        voice[(size_t) i] = (float) (0.15 * v * (std::sin (twoPi * t / 4.0) > -0.3 ? 1.0 : 0.0));
        for (int s : { 0, 3, 7, 10 })
            chords[(size_t) i] += 0.05f * (float) std::sin (twoPi * 220.0 * std::pow (2.0, s / 12.0) * t);
    }
    juce::AudioBuffer<float> mix (2, n);
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < 2; ++c)
            mix.setSample (c, i, drums[(size_t) i] + bass[(size_t) i] + voice[(size_t) i] + chords[(size_t) i]);

    docdj::MdxSeparator separator (folder);
    juce::AudioBuffer<float> v, d, b;
    juce::String error;
    REQUIRE (separator.separate (mix, v, d, b, {}, error));

    auto correlation = [] (const juce::AudioBuffer<float>& est, const std::vector<float>& truth)
    {
        double ab = 0.0, aa = 0.0, bb = 0.0;
        for (size_t i = 0; i < truth.size(); ++i)
        {
            const auto x = (double) est.getSample (0, (int) i);
            ab += x * truth[i];
            aa += x * x;
            bb += (double) truth[i] * truth[i];
        }
        return ab / std::sqrt (aa * bb + 1.0e-12);
    };
    CHECK (correlation (v, voice) > 0.95);
    CHECK (correlation (d, drums) > 0.9);
    CHECK (correlation (b, bass) > 0.8);
}

TEST_CASE ("Stems : séparation, cache sur disque, puis relecture du cache", "[stems][cache]")
{
    TempFolder temp;
    auto track = std::make_shared<docdj::LoadedTrack>();
    track->audio = sines ({ 330.0, 2000.0 }, 3.0);
    track->info.sampleRate = rate;
    track->info.lengthInSamples = track->audio.getNumSamples();
    track->info.file = temp.folder.getChildFile ("morceau.wav");
    track->info.file.replaceWithText ("x");

    docdj::StemsService service (temp.folder, std::make_unique<HalfVocals>());
    REQUIRE_FALSE (service.hasCachedStems (track->info.file));

    service.request (0, track, true);
    for (int i = 0; i < 200 && service.getStatus (0).state != docdj::StemsService::State::ready; ++i)
        juce::Thread::sleep (50);
    REQUIRE (service.getStatus (0).state == docdj::StemsService::State::ready);
    REQUIRE (service.hasCachedStems (track->info.file));
    REQUIRE (service.getCacheBytes() > 0);

    // Sans séparation permise, le cache suffit.
    service.request (1, track, false);
    for (int i = 0; i < 200 && service.getStatus (1).state != docdj::StemsService::State::ready; ++i)
        juce::Thread::sleep (50);
    REQUIRE (service.getStatus (1).state == docdj::StemsService::State::ready);

    service.clearCache();
    REQUIRE_FALSE (service.hasCachedStems (track->info.file));
}

TEST_CASE ("Stems : préparation à l'avance de fichiers de la bibliothèque", "[stems][cache]")
{
    TempFolder temp;
    juce::Array<juce::File> files;
    for (int k = 0; k < 2; ++k)
    {
        const auto file = temp.folder.getChildFile ("morceau" + juce::String (k) + ".wav");
        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> out (file.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (out.get(), rate, 2, 16, {}, 0));
        REQUIRE (writer != nullptr);
        out.release();
        const auto audio = sines ({ 220.0 * (k + 1), 1500.0 }, 2.0);
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
        writer.reset();
        files.add (file);
    }

    docdj::StemsService service (temp.folder, std::make_unique<HalfVocals>());
    service.prepareFiles (files);
    for (int i = 0; i < 400 && service.getPreparationPending() > 0; ++i)
        juce::Thread::sleep (50);
    REQUIRE (service.getPreparationPending() == 0);
    CHECK (service.hasCachedStems (files[0]));
    CHECK (service.hasCachedStems (files[1]));
    CHECK (service.getPreparationStatus().state == docdj::StemsService::State::ready);
}

TEST_CASE ("Stems : Melody = le reste, et la somme des parties redonne le morceau exact", "[stems]")
{
    docdj::LoadedTrack track;
    track.audio = sines ({ 100.0, 440.0, 3000.0, 8000.0 }, 1.0);
    track.info.sampleRate = rate;

    for (const bool withDrumParts : { false, true })
    {
        const auto stems = withDrumParts
            ? docdj::StemsService::buildStemSet (track, sines ({ 440.0 }, 1.0), sines ({ 3000.0, 8000.0 }, 1.0), sines ({ 100.0 }, 1.0),
                                                 sines ({ 3000.0 }, 1.0, 0.1f), sines ({ 8000.0 }, 1.0))
            : docdj::StemsService::buildStemSet (track, sines ({ 440.0 }, 1.0), sines ({ 3000.0, 8000.0 }, 1.0), sines ({ 100.0 }, 1.0));
        REQUIRE (stems->hasDrumParts == withDrumParts);

        juce::AudioBuffer<float> sum (2, track.audio.getNumSamples());
        sum.clear();
        for (int p = 0; p < (withDrumParts ? (int) docdj::StemSet::numParts : (int) docdj::StemSet::count); ++p)
            for (int c = 0; c < 2; ++c)
                sum.addFrom (c, 0, stems->audio[(size_t) p], c, 0, sum.getNumSamples());
        REQUIRE (maxDifference (sum, track.audio) < 1.0e-5);
        REQUIRE (stems->audio[docdj::StemSet::melody].getMagnitude (0, sum.getNumSamples()) < 1.0e-5f);
    }
}

TEST_CASE ("Stems : kick et charleston tirés d'une batterie connue (NMF)", "[stems][batterie]")
{
    // Batterie de synthèse à 100 BPM : kick (sinus qui descend), caisse claire (bruit + 185 Hz),
    // charleston (bruit aigu très court) en croches.
    const int n = (int) (10.0 * rate);
    juce::AudioBuffer<float> kick (2, n), snare (2, n), hat (2, n);
    for (auto* b : { &kick, &snare, &hat })
        b->clear();
    std::mt19937 random (3);
    std::normal_distribution<float> noise (0.0f, 1.0f);
    for (int step = 0; step * 0.3 < 10.0; ++step)
    {
        const auto s = (int) (step * 0.3 * rate);
        for (int i = 0; i < (int) (0.5 * rate) && s + i < n; ++i)
        {
            const auto t = i / rate;
            const auto pos = step % 8;
            float k = 0.0f, sn = 0.0f, h = 0.0f;
            if (pos == 0 || pos == 3 || pos == 4)
                k = (float) (std::sin (twoPi * (45.0 * t + 75.0 * 0.04 * (1.0 - std::exp (-t / 0.04)))) * std::exp (-t / 0.18));
            if (pos == 2 || pos == 6)
                sn = (float) (0.5 * noise (random) * std::exp (-t / 0.07) + 0.5 * std::sin (twoPi * 185.0 * t) * std::exp (-t / 0.05));
            if (t < 0.12)
                h = (float) (0.35 * (noise (random) - noise (random)) * std::exp (-t / 0.018));
            for (int c = 0; c < 2; ++c)
            {
                kick.addSample (c, s + i, k);
                snare.addSample (c, s + i, sn);
                hat.addSample (c, s + i, h);
            }
        }
    }
    juce::AudioBuffer<float> drums (2, n);
    for (int c = 0; c < 2; ++c)
    {
        drums.copyFrom (c, 0, kick, c, 0, n);
        drums.addFrom (c, 0, snare, c, 0, n);
        drums.addFrom (c, 0, hat, c, 0, n);
    }

    juce::AudioBuffer<float> estKick, estHat;
    REQUIRE (docdj::DrumSplitter::split (drums, rate, estKick, estHat));
    REQUIRE (estKick.getNumSamples() == n);

    auto sdr = [n] (const juce::AudioBuffer<float>& truth, const juce::AudioBuffer<float>& est)
    {
        double s = 0.0, e = 0.0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const auto t = (double) truth.getSample (c, i);
                s += t * t;
                e += (t - est.getSample (c, i)) * (t - est.getSample (c, i));
            }
        return 10.0 * std::log10 (s / (e + 1.0e-12));
    };
    const auto kickSdr = sdr (kick, estKick), hatSdr = sdr (hat, estHat);
    INFO ("kick " << kickSdr << " dB, charleston " << hatSdr << " dB");
    CHECK (kickSdr > 15.0);   // le kick sort proprement
    CHECK (hatSdr > 0.0);     // le charleston garde une partie du souffle de la caisse claire
}

TEST_CASE ("Deck : les 4 stems, mute et niveaux, sans allocation", "[stems][memoire]")
{
    docdj::LoadedTrack track;
    track.audio = sines ({ 220.0, 880.0 }, 4.0);
    track.info.sampleRate = rate;
    track.info.lengthInSamples = track.audio.getNumSamples();
    juce::AudioBuffer<float> silence (2, track.audio.getNumSamples());
    silence.clear();
    const auto rebuilt = docdj::StemsService::buildStemSet (track, sines ({ 880.0 }, 4.0), silence, silence);

    docdj::DeckPlayer player;
    player.prepare (rate);
    player.setTrack (&track);
    player.setStems (rebuilt.get());
    player.setPlaying (true);

    std::vector<float> left (512), right (512);
    const docdj::test::ScopedAllocationCounter counter;

    // Tous à 1 : le morceau tel quel.
    for (int i = 0; i < 20; ++i)
        player.render (left.data(), right.data(), 512);
    const auto position = (int) player.getPosition();
    REQUIRE (left[511] == Approx (track.audio.getSample (0, position - 1)).margin (1.0e-4));

    // Voix coupée : il ne reste que le 220 Hz.
    player.setStemGains ({ 0.0f, 1.0f, 1.0f, 1.0f });
    for (int i = 0; i < 40; ++i)
        player.render (left.data(), right.data(), 512);
    const auto p = (int) player.getPosition();
    REQUIRE (left[511] == Approx (0.2 * std::sin (twoPi * 220.0 * (p - 1) / rate)).margin (2.0e-3));

    REQUIRE (counter.count() == 0);
}

TEST_CASE ("BS-RoFormer en C++ : mêmes résultats que le code de référence PyTorch", "[stems][roformer]")
{
    // Poids (≈ 640 Mo) et tranche de référence (tests/tools/roformer_reference.py) : test fait à la main.
    const juce::File checkpoint (juce::SystemStats::getEnvironmentVariable ("DOCDJ_ROFORMER_CKPT", {}));
    const juce::File reference (juce::SystemStats::getEnvironmentVariable ("DOCDJ_ROFORMER_REF", {}));
    if (! checkpoint.existsAsFile() || ! reference.getChildFile ("output.f32").existsAsFile())
        SKIP ("Poids BS-RoFormer absents (DOCDJ_ROFORMER_CKPT, DOCDJ_ROFORMER_REF) : test fait à la main.");

    auto readFloats = [&reference] (const char* name)
    {
        juce::MemoryBlock block;
        reference.getChildFile (name).loadFileAsData (block);
        std::vector<float> v (block.getSize() / sizeof (float));
        std::memcpy (v.data(), block.getData(), block.getSize());
        return v;
    };

    docdj::BsRoformer model;
    juce::String error;
    REQUIRE (model.load (checkpoint, error));
    const auto input = readFloats ("input.f32"), expected = readFloats ("output.f32");
    REQUIRE (input.size() == 2 * (size_t) docdj::BsRoformer::chunkSize);

    // Étapes intermédiaires : écart relatif à la plus grande valeur.
    model.onIntermediate = [&] (const char* name, const std::vector<float>& values)
    {
        auto ref = readFloats ((juce::String (name) + ".f32").toRawUTF8());
        if (ref.size() != values.size())
            return;
        if (juce::String (name) == "time0")   // PyTorch : [bande][trame][dim] ; ici [trame][bande][dim]
        {
            std::vector<float> reordered (ref.size());
            constexpr int T = docdj::BsRoformer::frames, B = docdj::BsRoformer::numBands, D = docdj::BsRoformer::dim;
            for (int b = 0; b < B; ++b)
                for (int t = 0; t < T; ++t)
                    std::memcpy (reordered.data() + ((size_t) t * B + (size_t) b) * D, ref.data() + ((size_t) b * T + (size_t) t) * D, D * sizeof (float));
            ref = std::move (reordered);
        }
        // Écart quadratique relatif (les bandes presque muettes, normalisées, amplifient le moindre
        // écart d'arrondi : un écart maximal ne dirait rien).
        double difference = 0.0, energy = 0.0;
        for (size_t i = 0; i < ref.size(); ++i)
        {
            difference += (double) (ref[i] - values[i]) * (ref[i] - values[i]);
            energy += (double) ref[i] * ref[i];
        }
        const auto relative = std::sqrt (difference / (energy + 1.0e-30));
        // Écart donné pour information : il vient surtout des bandes presque muettes (le moindre
        // arrondi y est amplifié par la normalisation), sans effet sur le son (masque × spectre nul).
        WARN (name << " : écart relatif " << relative);
    };

    std::vector<float> left ((size_t) docdj::BsRoformer::chunkSize), right (left.size());
    const auto started = juce::Time::getMillisecondCounterHiRes();
    model.processChunk (input.data(), input.data() + docdj::BsRoformer::chunkSize, left.data(), right.data());
    WARN ("Une tranche de 8 s : " << juce::roundToInt ((juce::Time::getMillisecondCounterHiRes() - started) / 1000.0) << " s (calcul "
                                  << docdj::BsRoformer::getMatrixBackend() << ")");

    double error2 = 0.0, energy = 0.0;
    for (size_t i = 0; i < left.size(); ++i)
    {
        const auto e1 = left[i] - expected[i], e2 = right[i] - expected[left.size() + i];
        error2 += e1 * e1 + e2 * e2;
        energy += expected[i] * expected[i] + expected[left.size() + i] * expected[left.size() + i];
    }
    const auto agreement = 10.0 * std::log10 (energy / (error2 + 1.0e-20));
    INFO ("accord avec PyTorch : " << agreement << " dB");
    CHECK (agreement > 50.0);
}
