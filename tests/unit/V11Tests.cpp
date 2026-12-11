// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Version 1.1 : voix à part et routage des effets, KICK / HI-HAT, sampler 16 pads synchronisé,
// banque de samples, raccourcis clavier.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "AllocationCounter.h"
#include "AudioEngine/AudioEngine.h"
#include "AudioEngine/AudioRenderer.h"
#include "EffectsEngine/SampleLibrary.h"
#include "EffectsEngine/SamplerBank.h"
#include "Settings/AppSettings.h"
#include "StemsEngine/StemsService.h"
#include "UserInterface/KeyboardShortcuts.h"

using Catch::Approx;
using docdj::AudioCommand;
using docdj::FxParameters;

namespace
{
    constexpr double rate = 48000.0;
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    juce::AudioBuffer<float> sine (double frequency, double seconds, float level = 0.2f)
    {
        juce::AudioBuffer<float> b (2, (int) (seconds * rate));
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c)
                b.setSample (c, i, level * (float) std::sin (twoPi * frequency * i / rate));
        return b;
    }

    juce::AudioBuffer<float> silence (double seconds)
    {
        juce::AudioBuffer<float> b (2, (int) (seconds * rate));
        b.clear();
        return b;
    }

    /** Morceau = voix (880 Hz) + instrumental (220 Hz), et ses stems (la voix à part). */
    struct Song
    {
        docdj::LoadedTrack track;
        std::shared_ptr<docdj::StemSet> stems;

        Song (bool withVoice = true, bool withInstrument = true, double seconds = 6.0)
        {
            auto voice = withVoice ? sine (880.0, seconds) : silence (seconds);
            auto instrument = withInstrument ? sine (220.0, seconds) : silence (seconds);
            track.audio.makeCopyOf (voice);
            for (int c = 0; c < 2; ++c)
                track.audio.addFrom (c, 0, instrument, c, 0, instrument.getNumSamples());
            track.info.sampleRate = rate;
            track.info.lengthInSamples = track.audio.getNumSamples();
            stems = docdj::StemsService::buildStemSet (track, std::move (voice), silence (seconds), silence (seconds));
        }
    };

    /** Amplitude d'une fréquence dans un signal (Goertzel). */
    double amplitudeAt (const std::vector<float>& x, double frequency)
    {
        double s1 = 0.0, s2 = 0.0;
        const auto k = 2.0 * std::cos (twoPi * frequency / rate);
        for (auto v : x)
        {
            const auto s0 = v + k * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        return std::sqrt (s1 * s1 + s2 * s2 - k * s1 * s2) * 2.0 / (double) x.size();
    }

    /** Rendu de n échantillons du canal gauche de la sortie Master. */
    std::vector<float> renderLeft (docdj::AudioRenderer& renderer, int numSamples)
    {
        std::vector<float> out;
        std::vector<float> buffers[2] = { std::vector<float> (256), std::vector<float> (256) };
        float* outputs[2] = { buffers[0].data(), buffers[1].data() };
        for (int done = 0; done < numSamples; done += 256)
        {
            renderer.render (outputs, 2, 256);
            out.insert (out.end(), buffers[0].begin(), buffers[0].end());
        }
        return out;
    }

    void loadSong (docdj::AudioRenderer& renderer, Song& song, int deck = 0)
    {
        renderer.post (AudioCommand::load (deck, &song.track, (std::uint64_t) (1 + deck)));
        auto stems = AudioCommand::forDeck (AudioCommand::Type::setStems, deck, 0.0, 0.0, (std::uint64_t) (10 + deck));
        stems.track = song.stems.get();
        renderer.post (stems);
        renderer.post (AudioCommand::forDeck (AudioCommand::Type::setBeatgrid, deck, 120.0, 0.0));
        renderer.post (AudioCommand::forDeck (AudioCommand::Type::setPlaying, deck, 1.0));
    }
}

TEST_CASE ("Deck : voix à part, la somme des deux bus redonne le même son (varispeed et Key Lock)", "[v11][stems][memoire]")
{
    for (const bool keyLock : { false, true })
    {
        Song song;
        docdj::DeckPlayer normal, split;
        for (auto* p : { &normal, &split })
        {
            p->prepare (rate);
            p->setTrack (&song.track);
            p->setStems (song.stems.get());
            p->setKeyLock (keyLock);
            p->setTempoRatio (keyLock ? 1.06 : 1.0);
            p->setPlaying (true);
        }
        constexpr int blocks = 400, n = 256;
        std::vector<float> l1 (n), r1 (n), l2 (n), r2 (n), vl (n), vr (n);
        std::vector<float> sumNormal ((size_t) (blocks * n)), sumSplit ((size_t) (blocks * n)), vocal ((size_t) (blocks * n));
        const docdj::test::ScopedAllocationCounter counter;
        for (int block = 0; block < blocks; ++block)
        {
            // La voix sort à part au bloc 100 et revient dans le deck au bloc 300 (fondu avec le Key Lock).
            split.setSplitVocals (block >= 100 && block < 300);
            normal.render (l1.data(), r1.data(), n);
            split.render (l2.data(), r2.data(), vl.data(), vr.data(), n);
            for (int i = 0; i < n; ++i)
            {
                const auto j = (size_t) (block * n + i);
                sumNormal[j] = l1[(size_t) i];
                sumSplit[j] = l2[(size_t) i] + vl[(size_t) i];
                vocal[j] = vl[(size_t) i];
            }
            if (block >= 110 && block < 300)
                REQUIRE (split.isSplit());
            if (block >= 310)
                REQUIRE_FALSE (split.isSplit());
        }
        CHECK (counter.count() == 0);

        // Le bus voix (pendant la séparation) : la voix, pas l'instrumental.
        const std::vector<float> during (vocal.begin() + 120 * n, vocal.begin() + 290 * n);
        CHECK (amplitudeAt (during, 880.0) > 0.15);
        CHECK (amplitudeAt (during, 220.0) < 0.002);

        if (! keyLock)
        {
            // Sans Key Lock : exactement le même son, au même endroit.
            double worst = 0.0;
            for (size_t i = 0; i < sumNormal.size(); ++i)
                worst = juce::jmax (worst, (double) std::abs (sumNormal[i] - sumSplit[i]));
            CHECK (worst < 1.0e-5);
        }
        else
        {
            // Avec Key Lock : deux Stretch différents, en fondu. Même niveau bloc par bloc (± 1,5 dB),
            // et pas de clic : aucun saut d'un échantillon au suivant plus grand qu'en lecture normale.
            double worstDb = 0.0, jumpNormal = 0.0, jumpSplit = 0.0;
            for (int block = 20; block < blocks; ++block)
            {
                double eN = 0.0, eS = 0.0;
                for (int i = 0; i < n; ++i)
                {
                    const auto j = (size_t) (block * n + i);
                    eN += sumNormal[j] * sumNormal[j];
                    eS += sumSplit[j] * sumSplit[j];
                    jumpNormal = juce::jmax (jumpNormal, (double) std::abs (sumNormal[j] - sumNormal[j - 1]));
                    jumpSplit = juce::jmax (jumpSplit, (double) std::abs (sumSplit[j] - sumSplit[j - 1]));
                }
                worstDb = juce::jmax (worstDb, std::abs (10.0 * std::log10 ((eS + 1.0e-12) / (eN + 1.0e-12))));
            }
            INFO ("écart de niveau max " << worstDb << " dB ; sauts : " << jumpNormal << " / " << jumpSplit);
            CHECK (worstDb < 1.5);
            CHECK (jumpSplit < 1.5 * jumpNormal);
        }
    }
}

TEST_CASE ("Effets : routage VOCAL, INSTRU et ENSEMBLE réellement appliqué", "[v11][effets]")
{
    // Écho fort (1/4 de temps) : sur un sinus, il change l'amplitude de la fréquence qu'il traite
    // (les répétitions ne tombent pas en phase), et seulement celle de la source choisie.
    // Renvoie l'amplitude avec effet / sans effet, à 220 Hz (instrumental) et à 880 Hz (voix).
    auto run = [] (bool withVoice, bool withInstrument, int source)
    {
        Song song (withVoice, withInstrument);
        docdj::AudioRenderer renderer;
        renderer.prepare (rate);
        loadSong (renderer, song);
        auto& fx = renderer.getPadFxParameters (0, 1);
        fx.type = FxParameters::echo;
        fx.depth = 0.5f;   // assez fort pour se voir, sans que le limiteur du Master travaille
        fx.beats = 0.25f;
        fx.source = source;
        renderLeft (renderer, 24064);
        const auto dry = renderLeft (renderer, 24064);
        fx.on = true;
        renderLeft (renderer, 24064);
        const auto wet = renderLeft (renderer, 24064);
        return std::pair<double, double> { amplitudeAt (wet, 220.0) / juce::jmax (1.0e-9, amplitudeAt (dry, 220.0)),
                                           amplitudeAt (wet, 880.0) / juce::jmax (1.0e-9, amplitudeAt (dry, 880.0)) };
    };

    auto changed = [] (double ratio) { return std::abs (ratio - 1.0) > 0.2; };
    auto same = [] (double ratio) { return std::abs (ratio - 1.0) < 0.01; };

    const auto vocalOnly = run (true, true, FxParameters::vocal);
    INFO ("VOCAL : 220 Hz x" << vocalOnly.first << ", 880 Hz x" << vocalOnly.second);
    CHECK (changed (vocalOnly.second));   // la voix passe dans l'écho
    CHECK (same (vocalOnly.first));       // l'instrumental n'est pas touché

    const auto instrumentOnly = run (true, true, FxParameters::instrumental);
    CHECK (changed (instrumentOnly.first));
    CHECK (same (instrumentOnly.second));

    const auto whole = run (true, true, FxParameters::ensemble);
    CHECK (changed (whole.first));
    CHECK (changed (whole.second));
}

TEST_CASE ("Stems : KICK et HI-HAT coupent leur partie de la batterie", "[v11][stems]")
{
    const double seconds = 6.0;
    Song song (false, false, seconds);
    // Batterie = kick (60 Hz) + charleston (9 kHz) + reste (2 kHz).
    auto kick = sine (60.0, seconds), hat = sine (9000.0, seconds), rest = sine (2000.0, seconds);
    juce::AudioBuffer<float> drums (2, kick.getNumSamples());
    for (int c = 0; c < 2; ++c)
    {
        drums.copyFrom (c, 0, kick, c, 0, drums.getNumSamples());
        drums.addFrom (c, 0, hat, c, 0, drums.getNumSamples());
        drums.addFrom (c, 0, rest, c, 0, drums.getNumSamples());
        song.track.audio.copyFrom (c, 0, drums, c, 0, drums.getNumSamples());
    }
    song.stems = docdj::StemsService::buildStemSet (song.track, silence (seconds), drums, silence (seconds), kick, hat);
    REQUIRE (song.stems->hasDrumParts);

    docdj::AudioRenderer renderer;
    renderer.prepare (rate);
    loadSong (renderer, song);
    auto& controls = renderer.getDeckControls (0);
    renderLeft (renderer, 9600);
    auto before = renderLeft (renderer, 9600);
    controls.kickMute = true;
    renderLeft (renderer, 9600);
    auto noKick = renderLeft (renderer, 9600);
    controls.kickMute = false;
    controls.hihatMute = true;
    renderLeft (renderer, 9600);
    auto noHat = renderLeft (renderer, 9600);

    CHECK (amplitudeAt (before, 60.0) > 0.05);
    CHECK (amplitudeAt (noKick, 60.0) < 0.01 * amplitudeAt (before, 60.0));
    CHECK (amplitudeAt (noKick, 9000.0) == Approx (amplitudeAt (before, 9000.0)).epsilon (0.05));
    CHECK (amplitudeAt (noHat, 9000.0) < 0.01 * amplitudeAt (before, 9000.0));
    CHECK (amplitudeAt (noHat, 60.0) == Approx (amplitudeAt (before, 60.0)).epsilon (0.05));
    CHECK (amplitudeAt (noHat, 2000.0) == Approx (amplitudeAt (before, 2000.0)).epsilon (0.05));
}

TEST_CASE ("Sampler : 16 pads, départ immédiat, volume par pad, synchro du tempo", "[v11][sampler][memoire]")
{
    REQUIRE (docdj::SamplerBank::numSlots == 16);
    auto sound = std::make_shared<docdj::SampleSound>();
    sound->audio = sine (1000.0, 1.0, 0.5f);
    sound->sampleRate = rate;
    sound->bpm = 120.0;

    docdj::SamplerBank bank;
    bank.prepare (rate);
    bank.setSound (13, sound.get());   // pad 6 du Deck B
    std::array<float, docdj::SamplerBank::numSlots> gains;
    gains.fill (1.0f);
    std::array<double, docdj::SamplerBank::numSlots> tempos {};
    std::vector<float> l (480), r (480);
    const docdj::test::ScopedAllocationCounter counter;

    // Départ immédiat : le son est là dès le bloc qui suit l'appui (après un fondu de quelques ms).
    bank.trigger (13, true);
    bank.render (l.data(), r.data(), 480, 1.0f, gains, tempos);
    CHECK (juce::FloatVectorOperations::findMaximum (l.data(), 480) > 0.2f);

    // Volume du pad à 0 : silence.
    gains[13] = 0.0f;
    bank.render (l.data(), r.data(), 480, 1.0f, gains, tempos);
    CHECK (juce::FloatVectorOperations::findMaximum (l.data(), 480) == 0.0f);
    gains[13] = 1.0f;

    // Synchro : son à 120 BPM suivi à 132 BPM → il joue 10 % plus vite (fin du son plus tôt).
    auto length = [&] (double tempo)
    {
        tempos[13] = tempo;
        bank.trigger (13, true);
        int blocks = 0;
        while (bank.isPlaying (13) && blocks < 1000)
        {
            bank.render (l.data(), r.data(), 480, 1.0f, gains, tempos);
            ++blocks;
        }
        return blocks;
    };
    const auto normal = length (0.0), faster = length (132.0);
    CHECK (normal == 100);
    CHECK (faster == 91);
    CHECK (counter.count() == 0);
}

TEST_CASE ("Sampler : étirement au tempo sans changer la hauteur", "[v11][sampler]")
{
    docdj::SampleSound original;
    original.audio = sine (500.0, 2.0, 0.5f);
    original.sampleRate = rate;
    original.bpm = 100.0;
    const auto stretched = docdj::SampleLibrary::stretch (original, 1.25, 125.0);
    REQUIRE (stretched->bpm == 125.0);
    REQUIRE (stretched->audio.getNumSamples() == (int) std::round (2.0 * rate / 1.25));

    // Même hauteur : le 500 Hz reste un 500 Hz (au milieu du son).
    std::vector<float> middle (stretched->audio.getReadPointer (0) + 20000, stretched->audio.getReadPointer (0) + 50000);
    CHECK (amplitudeAt (middle, 500.0) > 0.3);
    CHECK (amplitudeAt (middle, 625.0) < 0.03);   // ce que donnerait un simple changement de vitesse
}

TEST_CASE ("Banque de samples : banques, import, réglages gardés d'un lancement à l'autre", "[v11][sampler]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("docdj-samples-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    folder.createDirectory();
    const auto wav = folder.getChildFile ("Mon son.wav");
    {
        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> out (wav.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (out.get(), rate, 2, 16, {}, 0));
        REQUIRE (writer != nullptr);
        out.release();
        const auto audio = sine (300.0, 0.5);
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    }

    docdj::AudioEngine engine;
    {
        docdj::AppSettings settings (folder.getChildFile ("test.settings"));
        docdj::SampleLibrary samples (engine, &settings, folder.getChildFile ("Samples"));
        REQUIRE (samples.getNumBanks() == 1);
        REQUIRE (samples.getBank (0).slots[0].name == "HORN");   // sons de départ

        const auto second = samples.addBank (juce::String::fromUTF8 ("Mes sons"));
        juce::String error;
        REQUIRE (samples.importFile (second, 2, wav, error));
        samples.renameSlot (second, 2, "Cri");
        samples.setSlotVolume (second, 2, 0.4f);
        samples.setSlotColour (second, 2, juce::Colours::orange);
        samples.setSlotBpm (second, 2, 128.0);
        samples.setDeckBank (1, second);
        samples.setDeckSync (1, docdj::SamplerParameters::master);

        // Le son est copié dans le dossier des samples et donné au moteur (pad 2 du Deck B = emplacement 10).
        REQUIRE (folder.getChildFile ("Samples").getChildFile ("Mon son.wav").existsAsFile());
        REQUIRE (engine.getSample (10) != nullptr);
        CHECK (engine.getSamplerParameters().slotVolume[10].load() == Approx (0.4f));
        CHECK (engine.getSamplerParameters().slotSync[10].load() == docdj::SamplerParameters::master);
    }
    {
        docdj::AppSettings settings (folder.getChildFile ("test.settings"));
        docdj::SampleLibrary samples (engine, &settings, folder.getChildFile ("Samples"));
        REQUIRE (samples.getNumBanks() == 2);
        const auto& slot = samples.getBank (1).slots[2];
        CHECK (samples.getBank (1).name == juce::String::fromUTF8 ("Mes sons"));
        CHECK (slot.name == "Cri");
        CHECK (slot.volume == Approx (0.4f));
        CHECK (slot.bpm == Approx (128.0));
        CHECK (slot.colour == juce::Colours::orange);
        CHECK (samples.getDeckBank (1) == 1);
        CHECK (samples.getDeckSync (1) == docdj::SamplerParameters::master);
        samples.clearSlot (1, 2);
        CHECK (samples.getBank (1).slots[2].isEmpty());
    }
    folder.deleteRecursively();
}

TEST_CASE ("Raccourcis clavier : Q = CUE 1 du Deck A, réglables et gardés", "[v11][clavier]")
{
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("docdj-keys-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()) + ".settings");
    {
        docdj::AppSettings settings (file);
        docdj::KeyboardShortcuts keys (&settings);
        const auto q = keys.findAction (juce::KeyPress ('q'));
        REQUIRE (q >= 0);
        const auto action = docdj::KeyboardShortcuts::getAction (q);
        CHECK (action.deck == 0);
        CHECK (action.kind == docdj::KeyboardShortcuts::hotCuePad);
        CHECK (action.index == 0);
        CHECK (keys.findAction (juce::KeyPress ('Q', juce::ModifierKeys::shiftModifier, 'Q')) == q);   // majuscule : même touche

        // Une touche ne sert qu'à une action : W passe de SAMPLER 3 du Deck B à PLAY du Deck A.
        const auto sampler3 = 35 + 3 * 8 + 2;
        const auto playA = 32;
        keys.setKey (sampler3, juce::KeyPress ('w'));
        keys.setKey (playA, juce::KeyPress ('w'));
        CHECK (keys.findAction (juce::KeyPress ('w')) == playA);
        CHECK_FALSE (keys.getKey (sampler3).isValid());
        CHECK (docdj::KeyboardShortcuts::getAction (playA).kind == docdj::KeyboardShortcuts::playPause);
    }
    {
        docdj::AppSettings settings (file);
        docdj::KeyboardShortcuts keys (&settings);
        CHECK (keys.findAction (juce::KeyPress ('w')) == 32);
        CHECK (keys.findAction (juce::KeyPress ('q')) == 0);
    }
    file.deleteFile();
}
