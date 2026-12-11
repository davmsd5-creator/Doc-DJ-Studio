// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Etapes 8 a 11 : BPM manuel, TAP, horloge Master, SYNC avec phase, Key Lock,
// jog, hot cues et boucles.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

#include "AllocationCounter.h"
#include "AudioEngine/AudioRenderer.h"
#include "BPMEngine/BpmMath.h"
#include "DeckEngine/DeckPlayer.h"

using Catch::Approx;
using docdj::AudioCommand;
using docdj::DeckPlayer;
using docdj::LoadedTrack;

namespace
{
    constexpr double rate = 48000.0;

    /** Morceau de clics : un clic à 2 kHz qui décroît vite, sur chaque temps, à partir de offset (s). */
    std::shared_ptr<LoadedTrack> makeClicks (double bpmValue, double seconds, double offset = 0.0)
    {
        auto track = std::make_shared<LoadedTrack>();
        const auto length = (int) (seconds * rate);
        track->audio.setSize (2, length);
        track->audio.clear();
        const auto period = 60.0 / bpmValue * rate;

        for (double beat = offset * rate; beat < length; beat += period)
            for (int i = 0; i < 480 && (int) beat + i < length; ++i)
            {
                const auto v = 0.8f * (float) (std::sin (juce::MathConstants<double>::twoPi * 2000.0 * i / rate)
                                               * std::exp (-i / 60.0));
                track->audio.setSample (0, (int) beat + i, v);
                track->audio.setSample (1, (int) beat + i, v);
            }

        track->info.sampleRate = rate;
        track->info.sourceChannels = 2;
        track->info.lengthInSamples = length;
        return track;
    }

    std::shared_ptr<LoadedTrack> makeSine (double frequency, double seconds)
    {
        auto track = std::make_shared<LoadedTrack>();
        const auto length = (int) (seconds * rate);
        track->audio.setSize (2, length);
        for (int i = 0; i < length; ++i)
        {
            const auto v = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * i / rate);
            track->audio.setSample (0, i, v);
            track->audio.setSample (1, i, v);
        }
        track->info.sampleRate = rate;
        track->info.sourceChannels = 2;
        track->info.lengthInSamples = length;
        return track;
    }

    std::vector<float> renderDeck (DeckPlayer& player, int numSamples, int block = 256)
    {
        std::vector<float> left ((size_t) numSamples), right ((size_t) numSamples);
        for (int start = 0; start < numSamples; start += block)
        {
            const auto n = juce::jmin (block, numSamples - start);
            player.render (left.data() + start, right.data() + start, n);
        }
        return left;
    }

    /** Fréquence d'une sinusoïde, par les passages à zéro montants. */
    double measureFrequency (const std::vector<float>& x, size_t from)
    {
        int crossings = 0;
        double first = -1.0, last = -1.0;
        for (auto i = from + 1; i < x.size(); ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f)
            {
                const auto t = (double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]);
                if (first < 0.0)
                    first = t;
                last = t;
                ++crossings;
            }
        return crossings > 1 ? (crossings - 1) * rate / (last - first) : 0.0;
    }

    /** Décalage (en échantillons) qui aligne le mieux b sur a. */
    int bestLag (const std::vector<float>& a, const std::vector<float>& b, size_t from, int maxLag)
    {
        int best = 0;
        double bestScore = -1.0e30;
        for (int lag = -maxLag; lag <= maxLag; ++lag)
        {
            double score = 0.0;
            for (auto i = from; i + (size_t) maxLag < a.size(); i += 2)
                score += (double) std::abs (a[i]) * std::abs (b[(size_t) ((int) i + lag)]);
            if (score > bestScore)
            {
                bestScore = score;
                best = lag;
            }
        }
        return best;
    }

    struct RendererRig
    {
        docdj::AudioRenderer renderer;
        std::vector<float> buffers[4];
        float* outputs[4];

        RendererRig()
        {
            renderer.prepare (rate);
            for (int c = 0; c < 4; ++c)
            {
                buffers[c].assign (512, 0.0f);
                outputs[c] = buffers[c].data();
            }
        }

        void load (int deck, const LoadedTrack& track, double bpmValue, double firstBeatSeconds, std::uint64_t number)
        {
            renderer.post (AudioCommand::load (deck, &track, number));
            renderer.post (AudioCommand::forDeck (AudioCommand::Type::setBeatgrid, deck, bpmValue, firstBeatSeconds * rate));
        }

        void run (double seconds)
        {
            for (int i = 0; i < (int) (seconds * rate / 512); ++i)
                renderer.render (outputs, 4, 512);
        }

        double phaseError (int a, int b) const
        {
            return docdj::bpm::wrapPhase (renderer.getDeckFeedback (a).beats.load() - renderer.getDeckFeedback (b).beats.load());
        }
    };
}

TEST_CASE ("Calculs de tempo : pitch, ratio, demi-tons", "[bpm]")
{
    using namespace docdj::bpm;
    REQUIRE (pitchRatio (98.0, 100.0) == Approx (0.98));
    REQUIRE (pitchPercent (0.98) == Approx (-2.0));
    REQUIRE (ratioFromPercent (8.0) == Approx (1.08));
    REQUIRE (semitoneShift (2.0) == Approx (12.0));
    REQUIRE (semitoneShift (1.0) == Approx (0.0));
    REQUIRE (clean (127.996) == Approx (128.0));
    REQUIRE (clean (0.0) == 0.0);
    REQUIRE (clean (1000.0) == maxBpm);
    REQUIRE (wrapPhase (0.75) == Approx (-0.25));
    REQUIRE (wrapPhase (-0.6) == Approx (0.4));
}

TEST_CASE ("SYNC : tempo exact, ×2 / ×½, ou refus hors de la plage", "[bpm][sync]")
{
    using namespace docdj::bpm;

    auto t = findSyncTarget (98.0, 100.0, 8.0);
    REQUIRE (t.possible);
    REQUIRE (t.ratio == Approx (0.98));
    REQUIRE (t.multiplier == 1.0);

    t = findSyncTarget (174.0, 87.0, 8.0);   // drum & bass sur un morceau à moitié tempo
    REQUIRE (t.possible);
    REQUIRE (t.multiplier == 0.5);
    REQUIRE (t.ratio == Approx (1.0));

    t = findSyncTarget (128.0, 100.0, 8.0);  // +28 % : hors de la plage, le deck ne bouge pas
    REQUIRE_FALSE (t.possible);
    REQUIRE (findSyncTarget (128.0, 100.0, 50.0).possible);
    REQUIRE_FALSE (findSyncTarget (128.0, 0.0, 8.0).possible);
}

TEST_CASE ("TAP tempo : moyenne des tapes, remise à zéro après une pause", "[bpm][tap]")
{
    docdj::TapTempo tap;
    REQUIRE (tap.tap (10.0) == 0.0);
    double t = 10.0;
    double result = 0.0;
    for (int i = 0; i < 8; ++i)
        result = tap.tap (t += 0.5);
    REQUIRE (result == Approx (120.0));

    // Une tape un peu en retard ne fait bouger la moyenne que de peu.
    REQUIRE (tap.tap (t += 0.52) == Approx (119.5).margin (0.5));

    // Pause de 3 s : on recommence.
    REQUIRE (tap.tap (t += 3.0) == 0.0);
    tap.tap (t += 0.4);
    REQUIRE (tap.getBpm() == Approx (150.0));
}

TEST_CASE ("Key Lock : le tempo change, la note reste ; sans Key Lock, la note monte", "[keylock]")
{
    const auto track = makeSine (440.0, 4.0);

    DeckPlayer varispeed, locked;
    for (auto* p : { &varispeed, &locked })
    {
        p->prepare (rate);
        p->setTrack (track.get());
        p->setTempoRatio (1.1);
        p->setPlaying (true);
    }
    locked.setKeyLock (true);

    const auto plain = renderDeck (varispeed, (int) rate);
    const auto keyed = renderDeck (locked, (int) rate);

    REQUIRE (measureFrequency (plain, 12000) == Approx (484.0).margin (1.0));
    REQUIRE (measureFrequency (keyed, 12000) == Approx (440.0).margin (2.0));

    // La position avance au même tempo dans les deux cas.
    REQUIRE (locked.getPosition() == Approx (varispeed.getPosition()).margin (2.0));
}

TEST_CASE ("Key Lock : le son reste calé sur la position (pas de retard audible)", "[keylock]")
{
    const auto track = makeClicks (120.0, 8.0, 0.1);

    for (const double ratio : { 1.0, 1.06, 0.94 })
    {
        DeckPlayer varispeed, locked;
        for (auto* p : { &varispeed, &locked })
        {
            p->prepare (rate);
            p->setTrack (track.get());
            p->seek (rate * 1.0);
            p->setTempoRatio (ratio);
            p->setPlaying (true);
        }
        locked.setKeyLock (true);

        const auto a = renderDeck (varispeed, (int) (3.0 * rate));
        const auto b = renderDeck (locked, (int) (3.0 * rate));

        // Moins de 3 ms d'écart entre le son avec et sans Key Lock.
        CHECK (std::abs (bestLag (a, b, 4800, 400)) < 144);
    }
}

TEST_CASE ("SYNC : le Deck B prend le tempo et la phase du Deck A", "[sync]")
{
    const auto trackA = makeClicks (124.0, 30.0, 0.05);
    const auto trackB = makeClicks (120.0, 30.0, 0.31);

    RendererRig rig;
    rig.load (0, *trackA, 124.0, 0.05, 1);
    rig.load (1, *trackB, 120.0, 0.31, 2);
    rig.renderer.getClockParameters().source = (int) docdj::ClockSource::deckA;

    rig.renderer.post (AudioCommand::forDeck (AudioCommand::Type::setPlaying, 0, 1.0));
    rig.run (0.5);
    rig.renderer.post (AudioCommand::forDeck (AudioCommand::Type::seek, 1, 3.17 * rate));
    rig.renderer.post (AudioCommand::forDeck (AudioCommand::Type::setPlaying, 1, 1.0));
    rig.run (1.0);

    // Sans SYNC : tempos différents, phase quelconque.
    REQUIRE (rig.renderer.getDeckFeedback (1).bpm.load() == Approx (120.0));

    rig.renderer.getDeckControls (1).sync = true;
    rig.run (0.1);
    REQUIRE (rig.renderer.getDeckFeedback (1).bpm.load() == Approx (124.0));
    REQUIRE (rig.renderer.getDeckFeedback (1).syncStatus.load() == (int) docdj::SyncStatus::locked);
    REQUIRE (rig.renderer.getDeckFeedback (0).syncStatus.load() == (int) docdj::SyncStatus::master);
    REQUIRE (std::abs (rig.phaseError (0, 1)) < 0.01);

    // La phase reste calée dans la durée.
    rig.run (10.0);
    REQUIRE (std::abs (rig.phaseError (0, 1)) < 0.01);

    // Un fader de pitch bougé sur le Master : le Deck B suit.
    rig.renderer.getDeckControls (0).pitch = 0.25f;   // +2 % sur ±8 %
    rig.run (2.0);
    REQUIRE (rig.renderer.getDeckFeedback (1).bpm.load() == Approx (124.0 * 1.02).margin (0.01));
    REQUIRE (std::abs (rig.phaseError (0, 1)) < 0.01);
}

TEST_CASE ("SYNC hors de la plage : le deck ne bouge pas et le signale", "[sync]")
{
    const auto trackA = makeClicks (140.0, 10.0);
    const auto trackB = makeClicks (100.0, 10.0);

    RendererRig rig;
    rig.load (0, *trackA, 140.0, 0.0, 1);
    rig.load (1, *trackB, 100.0, 0.0, 2);
    rig.renderer.getDeckControls (1).sync = true;
    rig.renderer.post (AudioCommand::forDeck (AudioCommand::Type::setPlaying, 1, 1.0));
    rig.run (0.2);

    REQUIRE (rig.renderer.getDeckFeedback (1).syncStatus.load() == (int) docdj::SyncStatus::outOfRange);
    REQUIRE (rig.renderer.getDeckFeedback (1).bpm.load() == Approx (100.0));

    rig.renderer.getDeckControls (1).pitchRange = 50.0f;
    rig.run (0.2);
    REQUIRE (rig.renderer.getDeckFeedback (1).bpm.load() == Approx (140.0));
}

TEST_CASE ("Horloge externe : BPM saisi, phase calée au TAP", "[sync][clock]")
{
    const auto track = makeClicks (126.0, 20.0, 0.2);

    RendererRig rig;
    rig.load (0, *track, 126.0, 0.2, 1);
    auto& clockParameters = rig.renderer.getClockParameters();
    clockParameters.source = (int) docdj::ClockSource::external;
    clockParameters.externalBpm = 125.5;
    rig.renderer.getDeckControls (0).sync = true;
    rig.renderer.post (AudioCommand::forDeck (AudioCommand::Type::setPlaying, 0, 1.0));
    rig.run (1.0);

    REQUIRE (rig.renderer.getClockFeedback().bpm.load() == Approx (125.5));
    REQUIRE (rig.renderer.getDeckFeedback (0).bpm.load() == Approx (125.5));

    const auto clockBeats = [&] { return rig.renderer.getClockFeedback().beats.load(); };
    const auto deckBeats = [&] { return rig.renderer.getDeckFeedback (0).beats.load(); };
    REQUIRE (std::abs (docdj::bpm::wrapPhase (clockBeats() - deckBeats())) < 0.01);

    // Le DJ tape : un temps tombe maintenant, le deck suit tout de suite.
    rig.renderer.post (AudioCommand::forDeck (AudioCommand::Type::clockShiftPhase, 0, 0.3));
    rig.run (0.3);
    REQUIRE (std::abs (docdj::bpm::wrapPhase (clockBeats() - deckBeats())) < 0.01);
    rig.renderer.post (AudioCommand::forDeck (AudioCommand::Type::clockAlignBeat, 0));
    rig.run (0.05);
    REQUIRE (std::abs (docdj::bpm::wrapPhase (clockBeats() - deckBeats())) < 0.01);
}

TEST_CASE ("Hot cues : pose, saut, effacement", "[hotcue]")
{
    const auto track = makeClicks (120.0, 20.0);
    DeckPlayer player;
    player.prepare (rate);
    player.setTrack (track.get());
    player.setBeatgrid (120.0, 0.0);

    player.seek (2.1 * rate);   // près du 5e temps (2,0 s) : calé grâce au quantize
    player.hotCue (0);
    REQUIRE (player.getHotCue (0) == Approx (2.0 * rate));

    player.setQuantize (false);
    player.seek (5.123 * rate);
    player.hotCue (1);
    REQUIRE (player.getHotCue (1) == Approx (5.123 * rate));

    player.setPlaying (true);
    renderDeck (player, 4800);
    player.hotCue (0);
    REQUIRE (player.getPosition() == Approx (2.0 * rate));
    REQUIRE (player.isPlaying());

    player.deleteHotCue (0);
    REQUIRE (player.getHotCue (0) < 0.0);
}

TEST_CASE ("Boucles : auto loop de 4 temps, sortie, demi et double, saut de temps", "[loop]")
{
    const auto track = makeClicks (120.0, 30.0);
    DeckPlayer player;
    player.prepare (rate);
    player.setTrack (track.get());
    player.setBeatgrid (120.0, 0.0);
    player.seek (4.2 * rate);
    player.setPlaying (true);

    player.autoLoop (4.0);   // départ au temps en cours (4,0 s), 4 temps = 2 s
    REQUIRE (player.isLooping());
    REQUIRE (player.getLoopStart() == Approx (4.0 * rate));
    REQUIRE (player.getLoopEnd() == Approx (6.0 * rate));

    renderDeck (player, (int) (5.0 * rate));
    REQUIRE (player.getPosition() >= 4.0 * rate);
    REQUIRE (player.getPosition() < 6.0 * rate);

    player.resizeLoop (0.5);
    REQUIRE (player.getLoopEnd() == Approx (5.0 * rate));
    renderDeck (player, (int) (3.0 * rate));
    REQUIRE (player.getPosition() < 5.0 * rate);

    player.exitLoop();
    REQUIRE_FALSE (player.isLooping());
    renderDeck (player, (int) (2.0 * rate));
    REQUIRE (player.getPosition() > 5.0 * rate);

    const auto before = player.getPosition();
    player.beatJump (-8.0);
    REQUIRE (player.getPosition() == Approx (before - 4.0 * rate));
}

TEST_CASE ("Boucles avec Key Lock : la position reste dans la boucle", "[loop][keylock]")
{
    const auto track = makeClicks (120.0, 30.0);
    DeckPlayer player;
    player.prepare (rate);
    player.setTrack (track.get());
    player.setBeatgrid (120.0, 0.0);
    player.setKeyLock (true);
    player.setTempoRatio (1.05);
    player.seek (8.0 * rate);
    player.setPlaying (true);
    player.autoLoop (2.0);

    for (int i = 0; i < 40; ++i)
    {
        renderDeck (player, 4800);
        REQUIRE (player.getPosition() >= 8.0 * rate - 1.0);
        REQUIRE (player.getPosition() <= 9.0 * rate + 1.0);
    }
}

TEST_CASE ("Jog : scratch main posée, nudge sans la main, reprise après le scratch", "[jog]")
{
    const auto track = makeSine (220.0, 20.0);
    DeckPlayer player;
    player.prepare (rate);
    player.setTrack (track.get());
    player.seek (5.0 * rate);
    player.setPlaying (true);
    renderDeck (player, 4800);

    // Main posée : le disque s'arrête, puis suit la main (un tour = 1,8 s).
    player.setJogTouched (true);
    renderDeck (player, 4800);
    const auto held = player.getPosition();
    renderDeck (player, 4800);
    REQUIRE (player.getPosition() == Approx (held).margin (rate * 0.005));

    player.moveJog (0.1);
    renderDeck (player, 9600);
    REQUIRE (player.getPosition() == Approx (held + 0.18 * rate).margin (rate * 0.01));

    // Main levée : le moteur repart à vitesse normale.
    player.setJogTouched (false);
    renderDeck (player, 9600);
    const auto p1 = player.getPosition();
    renderDeck (player, 4800);
    REQUIRE (player.getPosition() - p1 == Approx (4800.0).margin (1.0));

    // Nudge : un tour sans toucher décale de 0,18 s, rattrapé en douceur.
    const auto p2 = player.getPosition();
    player.moveJog (1.0);
    renderDeck (player, (int) (6.0 * rate));
    REQUIRE (player.getPosition() - p2 == Approx (6.0 * rate + 0.18 * rate).margin (rate * 0.002));
}

TEST_CASE ("Tempo, SYNC, Key Lock, jog et boucles : aucune allocation dans le rendu", "[sync][memoire]")
{
    const auto trackA = makeClicks (128.0, 30.0);
    const auto trackB = makeClicks (126.0, 30.0);

    RendererRig rig;
    rig.load (0, *trackA, 128.0, 0.0, 1);
    rig.load (1, *trackB, 126.0, 0.0, 2);
    rig.run (0.1);

    const docdj::test::ScopedAllocationCounter counter;
    auto& r = rig.renderer;
    r.getDeckControls (1).sync = true;
    r.getDeckControls (0).keyLock = true;
    r.getDeckControls (1).keyLock = true;
    r.getDeckControls (0).pitch = 0.5f;
    r.post (AudioCommand::forDeck (AudioCommand::Type::setPlaying, 0, 1.0));
    r.post (AudioCommand::forDeck (AudioCommand::Type::setPlaying, 1, 1.0));
    rig.run (1.0);
    r.post (AudioCommand::forDeck (AudioCommand::Type::autoLoop, 0, 2.0));
    r.post (AudioCommand::forDeck (AudioCommand::Type::hotCue, 1, 1.0, 0.0, 3));
    rig.run (1.0);
    r.getDeckControls (1).jogTouched = true;
    r.getDeckControls (1).addJogTurns (-0.2);
    rig.run (0.3);
    r.getDeckControls (1).jogTouched = false;
    r.post (AudioCommand::forDeck (AudioCommand::Type::hotCue, 1, 1.0, 0.0, 3));
    r.post (AudioCommand::forDeck (AudioCommand::Type::beatJump, 0, 4.0));
    rig.run (1.0);

    REQUIRE (counter.count() == 0);
}

TEST_CASE ("Waveform : les graves, les médiums et les aigus vont dans leur bande", "[waveform]")
{
    for (const auto& [frequency, band] : { std::pair { 60.0, 0 }, std::pair { 900.0, 1 }, std::pair { 8000.0, 2 } })
    {
        const auto track = makeSine (frequency, 1.0);
        const auto wave = docdj::computeWaveform (track->audio, rate);
        REQUIRE (wave.getNumBins() == (int) std::ceil (rate / docdj::WaveformData::samplesPerBin));

        float peaks[3];
        wave.getPeaks (100.0, 300.0, peaks[0], peaks[1], peaks[2]);
        for (int b = 0; b < 3; ++b)
            if (b != band)
                CHECK (peaks[b] * peaks[b] < peaks[band] * peaks[band] * 0.5f);   // échelle racine : on compare les niveaux
        CHECK (peaks[band] > 0.5f);
    }
}
