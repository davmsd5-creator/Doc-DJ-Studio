// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioEngine/AudioRenderer.h"

#include <cmath>

#include "BPMEngine/BpmMath.h"
#include "StemsEngine/StemSet.h"

namespace docdj
{
    AudioRenderer::AudioRenderer()
        : deckBuffers (2 * kMaxDecks, maxInternalBlockSize),
          masterBuffer (2, maxInternalBlockSize),
          phonesBuffer (2, maxInternalBlockSize)
    {
        vocalBuffers.setSize (2 * kMaxDecks, maxInternalBlockSize);
        vocalBuffers.clear();
        samplerBuffer.setSize (2, maxInternalBlockSize);
        samplerBuffer.clear();
        fxParameters[1].deck = 1;
        deckBuffers.clear();
        masterBuffer.clear();
        phonesBuffer.clear();
        displayRatio.fill (1.0);
        prepare (48000.0);
    }

    bool AudioRenderer::post (const AudioCommand& command) noexcept
    {
        // Plusieurs écrivains (interface, MIDI) : ils passent l'un après l'autre.
        // Le thread audio, seul lecteur, ne prend jamais ce verrou.
        const juce::SpinLock::ScopedLockType lock (postLock);
        return commands.push (command);
    }

    void AudioRenderer::prepare (double sampleRate)
    {
        testTone.prepare (sampleRate);
        testToneAudible.store (false, std::memory_order_relaxed);

        for (auto& deck : decks)
            deck.prepare (sampleRate);

        clock.prepare (sampleRate);
        for (auto& unit : fx)
            unit.prepare (sampleRate);
        for (auto& deckFx : padFx)
            for (auto& unit : deckFx)
                unit.prepare (sampleRate);
        sampler.prepare (sampleRate);
        mixer.prepare (sampleRate, maxInternalBlockSize);
        restartCount.fetch_add (1, std::memory_order_release);
    }

    void AudioRenderer::render (float* const* outputs, int numChannels, int numSamples) noexcept
    {
        AudioCommand command;
        while (commands.pop (command))
            handle (command);

        for (int channel = 0; channel < numChannels; ++channel)
            if (outputs[channel] != nullptr)
                juce::FloatVectorOperations::clear (outputs[channel], numSamples);

        float* masterLeft  = numChannels > 0 ? outputs[0] : nullptr;
        float* masterRight = numChannels > 1 ? outputs[1] : nullptr;
        float* phonesLeft  = numChannels > 3 ? outputs[2] : nullptr;
        float* phonesRight = numChannels > 3 ? outputs[3] : nullptr;
        const bool hasPhones = phonesLeft != nullptr && phonesRight != nullptr;

        std::array<bool, kMaxDecks> active {};

        for (int start = 0; start < numSamples; start += maxInternalBlockSize)
        {
            const auto blockSize = juce::jmin (maxInternalBlockSize, numSamples - start);

            // Horloge Master au début du bloc, puis tempo et phase de chaque deck.
            std::array<DeckClockInfo, 2> info {};
            for (size_t d = 0; d < 2; ++d)
            {
                const auto& deck = decks[d];
                if (deck.getTrack() != nullptr && deck.getNativeBpm() > 0.0)
                    info[d] = { deck.getNativeBpm() * deck.getTempoRatio(), deck.getBeats(), deck.isPlayingForward() };
            }

            const auto source = (ClockSource) juce::jlimit (0, 3, clockParameters.source.load (std::memory_order_relaxed));
            const auto manualBpm = source == ClockSource::internal ? clockParameters.internalBpm.load (std::memory_order_relaxed)
                                                                   : clockParameters.externalBpm.load (std::memory_order_relaxed);
            clock.update (source, manualBpm, info[0], info[1]);

            for (int d = 0; d < kMaxDecks; ++d)
                applyDeckControls (d, source);
            forcePhaseAlign = false;

            // Voix à part quand un effet (pad ou unité) vise VOCAL ou INSTRU sur un deck qui a ses stems.
            for (size_t d = 0; d < decks.size(); ++d)
            {
                bool wantSplit = false;
                if (decks[d].getStems() != nullptr)
                {
                    for (size_t s = 0; s < (size_t) numPadFx; ++s)
                        wantSplit = wantSplit || (padFxParameters[d][s].source.load (std::memory_order_relaxed) != FxParameters::ensemble
                                                  && (padFxParameters[d][s].on.load (std::memory_order_relaxed) || padFx[d][s].isActive()));
                    for (size_t u = 0; u < fx.size(); ++u)
                        wantSplit = wantSplit || (fxParameters[u].deck.load (std::memory_order_relaxed) == (int) d
                                                  && fxParameters[u].source.load (std::memory_order_relaxed) != FxParameters::ensemble
                                                  && (fxParameters[u].on.load (std::memory_order_relaxed) || fx[u].isActive()));
                }
                decks[d].setSplitVocals (wantSplit);
            }

            // Un seul départ de Key Lock par bloc (le calcul le plus lourd) : les autres attendent un bloc.
            bool reseedUsed = false;
            for (size_t d = 0; d < decks.size(); ++d)
            {
                active[d] = decks[d].getTrack() != nullptr;
                if (active[d])
                {
                    decks[d].render (deckBuffers.getWritePointer ((int) (2 * d)),
                                     deckBuffers.getWritePointer ((int) (2 * d + 1)),
                                     vocalBuffers.getWritePointer ((int) (2 * d)),
                                     vocalBuffers.getWritePointer ((int) (2 * d + 1)),
                                     blockSize, ! reseedUsed);
                    reseedUsed = reseedUsed || decks[d].didReseed();
                }
            }

            clock.advance (blockSize);

            // Effets de chaque deck (avant le mixer), calés sur le BPM du deck.
            for (int d = 0; d < kMaxDecks; ++d)
                if (active[(size_t) d])
                    processDeckEffects (d, blockSize);

            // Sampler : volume de chaque pad, et tempo suivi (Deck A, Deck B ou Master).
            std::array<float, SamplerBank::numSlots> padGains {};
            std::array<double, SamplerBank::numSlots> padTempos {};
            for (size_t s = 0; s < padGains.size(); ++s)
            {
                padGains[s] = samplerParameters.slotVolume[s].load (std::memory_order_relaxed);
                switch (samplerParameters.slotSync[s].load (std::memory_order_relaxed))
                {
                    case SamplerParameters::deckA:
                    case SamplerParameters::deckB:
                    {
                        const auto& deck = decks[(size_t) (samplerParameters.slotSync[s].load (std::memory_order_relaxed) - 1)];
                        padTempos[s] = deck.getTrack() != nullptr ? deck.getNativeBpm() * deck.getTempoRatio() : 0.0;
                        break;
                    }
                    case SamplerParameters::master:
                        padTempos[s] = clock.isValid() ? clock.getBpm() : 0.0;
                        break;
                    default:
                        break;
                }
            }
            sampler.render (samplerBuffer.getWritePointer (0), samplerBuffer.getWritePointer (1), blockSize,
                            juce::jlimit (0.0f, 1.0f, samplerParameters.volume.load (std::memory_order_relaxed)),
                            padGains, padTempos);

            mixer.process (deckBuffers, active, blockSize,
                           masterBuffer.getWritePointer (0), masterBuffer.getWritePointer (1),
                           hasPhones ? phonesBuffer.getWritePointer (0) : nullptr,
                           hasPhones ? phonesBuffer.getWritePointer (1) : nullptr,
                           samplerBuffer.getReadPointer (0), samplerBuffer.getReadPointer (1));

            if (hasPhones)
            {
                juce::FloatVectorOperations::copy (phonesLeft + start, phonesBuffer.getReadPointer (0), blockSize);
                juce::FloatVectorOperations::copy (phonesRight + start, phonesBuffer.getReadPointer (1), blockSize);
            }

            if (masterLeft != nullptr)
                juce::FloatVectorOperations::copy (masterLeft + start, masterBuffer.getReadPointer (0), blockSize);
            if (masterRight != nullptr)
                juce::FloatVectorOperations::copy (masterRight + start, masterBuffer.getReadPointer (1), blockSize);
        }

        testTone.addTo (outputs, juce::jmin (numChannels, masterChannels), numSamples);

        // Sécurité : jamais de valeur folle vers les enceintes ou le casque (ce bloc sort en silence).
        for (int channel = 0; channel < numChannels; ++channel)
            if (auto* out = outputs[channel])
                for (int i = 0; i < numSamples; ++i)
                    if (! std::isfinite (out[i]))
                    {
                        juce::FloatVectorOperations::clear (out, numSamples);
                        break;
                    }
        testToneAudible.store (testTone.isAudible(), std::memory_order_relaxed);

        publishFeedback();
    }

    void AudioRenderer::applyDeckControls (int d, ClockSource source) noexcept
    {
        auto& deck = decks[(size_t) d];
        auto& c = controls[(size_t) d];
        const bool syncOn = c.sync.load (std::memory_order_relaxed);

        if (deck.getTrack() == nullptr)
        {
            syncStatus[(size_t) d] = (int) SyncStatus::off;
            previousSync[(size_t) d] = syncOn;
            previousPlaying[(size_t) d] = false;
            c.jogTurns.store (0.0, std::memory_order_relaxed);
            return;
        }

        deck.setJogTouched (c.jogTouched.load (std::memory_order_relaxed));
        if (const auto turns = c.jogTurns.exchange (0.0, std::memory_order_relaxed); turns != 0.0)
            deck.moveJog (turns);
        deck.setKeyLock (c.keyLock.load (std::memory_order_relaxed));
        deck.setQuantize (c.quantize.load (std::memory_order_relaxed));

        // Stems : un solo coupe les autres, un mute coupe le sien.
        bool anySolo = false;
        for (auto& solo : c.stemSolo)
            anySolo = anySolo || solo.load (std::memory_order_relaxed);
        std::array<float, DeckPlayer::numParts> gains {};
        for (size_t s = 0; s < (size_t) DeckPlayer::numStems; ++s)
        {
            const bool silent = c.stemMute[s].load (std::memory_order_relaxed)
                                || (anySolo && ! c.stemSolo[s].load (std::memory_order_relaxed));
            gains[s] = silent ? 0.0f : juce::jlimit (0.0f, 1.0f, c.stemLevel[s].load (std::memory_order_relaxed));
        }
        gains[4] = c.kickMute.load (std::memory_order_relaxed) ? 0.0f : gains[3];
        gains[5] = c.hihatMute.load (std::memory_order_relaxed) ? 0.0f : gains[3];
        deck.setPartGains (gains);

        // Tempo : fader de pitch, ou SYNC sur l'horloge Master.
        const double range = juce::jlimit (1.0, 100.0, (double) c.pitchRange.load (std::memory_order_relaxed));
        double baseRatio = 1.0 + juce::jlimit (-1.0, 1.0, (double) c.pitch.load (std::memory_order_relaxed)) * range / 100.0;
        double correction = 0.0;

        const bool isMaster = (source == ClockSource::deckA && d == 0) || (source == ClockSource::deckB && d == 1);
        auto status = isMaster ? SyncStatus::master : SyncStatus::off;

        if (syncOn && ! isMaster)
        {
            if (deck.getNativeBpm() <= 0.0)
                status = SyncStatus::noBpm;
            else if (! clock.isValid())
                status = SyncStatus::noMaster;
            else
            {
                const auto target = bpm::findSyncTarget (clock.getBpm(), deck.getNativeBpm(), range);
                if (! target.possible)
                    status = SyncStatus::outOfRange;   // le deck ne bouge pas
                else
                {
                    status = SyncStatus::locked;
                    baseRatio = target.ratio;

                    if (deck.isPlayingForward() && ! deck.isScratching())
                    {
                        const auto error = bpm::wrapPhase (clock.getBeats() * target.multiplier - deck.getBeats());
                        const bool alignNow = ! previousSync[(size_t) d] || ! previousPlaying[(size_t) d] || forcePhaseAlign;

                        if (alignNow && std::abs (error) > 0.002)
                            deck.seek (deck.getPosition() + error * deck.getSamplesPerBeat());
                        else
                            correction = juce::jlimit (-maxPhaseCorrection, maxPhaseCorrection, error);
                    }
                }
            }
        }

        const auto bend = juce::jlimit (-1.0, 1.0, (double) c.bend.load (std::memory_order_relaxed)) * 0.04;
        deck.setTempoRatio (baseRatio * (1.0 + bend) * (1.0 + correction));

        displayRatio[(size_t) d] = baseRatio * (1.0 + bend);
        syncStatus[(size_t) d] = (int) status;
        previousSync[(size_t) d] = syncOn;
        previousPlaying[(size_t) d] = deck.isPlayingForward();
    }

    void AudioRenderer::handle (const AudioCommand& command) noexcept
    {
        const auto deckIndex = (size_t) juce::jlimit (0, kMaxDecks - 1, (int) command.deck);
        auto& deck = decks[deckIndex];
        const auto index = (int) command.number;

        switch (command.type)
        {
            case AudioCommand::Type::setTestToneEnabled:
                testTone.setEnabled (command.value > 0.5);
                break;

            case AudioCommand::Type::loadTrack:
                deck.setTrack (static_cast<const LoadedTrack*> (command.track));
                deckTrackNumbers[deckIndex] = command.number;
                deckStemsNumbers[deckIndex] = 0;
                appliedTrackNumber.store (command.number, std::memory_order_release);
                break;

            case AudioCommand::Type::setStems:
                deck.setStems (static_cast<const StemSet*> (command.track));
                deckStemsNumbers[deckIndex] = command.number;
                appliedObjectNumber.store (command.number, std::memory_order_release);
                break;

            case AudioCommand::Type::loadSample:
                sampler.setSound ((int) command.deck, static_cast<const SampleSound*> (command.track));
                appliedObjectNumber.store (command.number, std::memory_order_release);
                break;

            case AudioCommand::Type::triggerSample:
                sampler.trigger ((int) command.deck, command.value > 0.5);
                break;

            case AudioCommand::Type::playPause:      deck.playPause();                          break;
            case AudioCommand::Type::setPlaying:     deck.setPlaying (command.value > 0.5);     break;
            case AudioCommand::Type::cueDown:        deck.cueDown();                            break;
            case AudioCommand::Type::cueUp:          deck.cueUp();                              break;
            case AudioCommand::Type::seek:           deck.seek (command.value);                 break;
            case AudioCommand::Type::setBeatgrid:    deck.setBeatgrid (command.value, command.value2); break;
            case AudioCommand::Type::anchorBeatgrid: deck.anchorBeatgrid();                     break;
            case AudioCommand::Type::hotCue:         if (command.value > 0.5) deck.hotCue (index); break;
            case AudioCommand::Type::deleteHotCue:   deck.deleteHotCue (index);                 break;
            case AudioCommand::Type::setHotCueAt:    deck.setHotCue (index, command.value);     break;
            case AudioCommand::Type::loopIn:         deck.loopIn();                             break;
            case AudioCommand::Type::loopOut:        deck.loopOut();                            break;
            case AudioCommand::Type::autoLoop:       deck.autoLoop (command.value);             break;
            case AudioCommand::Type::exitLoop:       deck.exitLoop();                           break;
            case AudioCommand::Type::resizeLoop:     deck.resizeLoop (command.value);           break;
            case AudioCommand::Type::beatJump:       deck.beatJump (command.value);             break;
            case AudioCommand::Type::nudgePhase:     deck.nudgeBy (command.value * deck.getSamplesPerBeat()); break;

            case AudioCommand::Type::clockAlignBeat:
                clock.alignBeat();
                forcePhaseAlign = true;
                break;

            case AudioCommand::Type::clockShiftPhase:
                clock.shiftPhase (command.value);
                forcePhaseAlign = true;
                break;

        }
    }

    void AudioRenderer::processDeckEffects (int deck, int blockSize) noexcept
    {
        const auto d = (size_t) deck;
        auto& player = decks[d];
        auto bpmValue = player.getNativeBpm() * player.getTempoRatio();
        if (bpmValue <= 0.0)
            bpmValue = clock.isValid() ? clock.getBpm() : 120.0;

        float* left = deckBuffers.getWritePointer (2 * deck);
        float* right = deckBuffers.getWritePointer (2 * deck + 1);
        float* vocalLeft = vocalBuffers.getWritePointer (2 * deck);
        float* vocalRight = vocalBuffers.getWritePointer (2 * deck + 1);
        const bool split = player.isSplit();

        // 1. Effets sur une source (voix ou instrumental), quand la voix sort à part.
        auto partial = [&] (BeatFx& unit, const FxParameters& p)
        {
            const auto source = p.source.load (std::memory_order_relaxed);
            if (! split || source == FxParameters::ensemble)
                return;
            if (source == FxParameters::vocal)
                unit.process (vocalLeft, vocalRight, blockSize, p, bpmValue);
            else
                unit.process (left, right, blockSize, p, bpmValue);
        };
        for (size_t s = 0; s < (size_t) numPadFx; ++s)
            partial (padFx[d][s], padFxParameters[d][s]);
        for (size_t u = 0; u < fx.size(); ++u)
            if (fxParameters[u].deck.load (std::memory_order_relaxed) == deck)
                partial (fx[u], fxParameters[u]);

        if (split)
        {
            juce::FloatVectorOperations::add (left, vocalLeft, blockSize);
            juce::FloatVectorOperations::add (right, vocalRight, blockSize);
        }

        // 2. Effets sur tout le deck (source ENSEMBLE).
        auto whole = [&] (BeatFx& unit, const FxParameters& p)
        {
            if (p.source.load (std::memory_order_relaxed) == FxParameters::ensemble)
                unit.process (left, right, blockSize, p, bpmValue);
        };
        for (size_t s = 0; s < (size_t) numPadFx; ++s)
            whole (padFx[d][s], padFxParameters[d][s]);
        for (size_t u = 0; u < fx.size(); ++u)
            if (fxParameters[u].deck.load (std::memory_order_relaxed) == deck)
                whole (fx[u], fxParameters[u]);
    }

    void AudioRenderer::publishFeedback() noexcept
    {
        constexpr auto relaxed = std::memory_order_relaxed;

        for (size_t d = 0; d < decks.size(); ++d)
        {
            const auto& deck = decks[d];
            auto& f = feedback[d];
            f.position.store (deck.getPosition(), relaxed);
            f.cuePoint.store (deck.getCuePoint(), relaxed);
            f.playing.store (deck.isPlaying(), relaxed);
            f.nativeBpm.store (deck.getNativeBpm(), relaxed);
            f.bpm.store (deck.getNativeBpm() * displayRatio[d], relaxed);
            f.pitchPercent.store (bpm::pitchPercent (displayRatio[d]), relaxed);
            f.beats.store (deck.getBeats(), relaxed);
            f.firstBeat.store (deck.getFirstBeat(), relaxed);
            f.syncStatus.store (syncStatus[d], relaxed);
            f.keyLock.store (deck.isKeyLockOn(), relaxed);
            f.scratching.store (deck.isScratching(), relaxed);
            f.looping.store (deck.isLooping(), relaxed);
            f.loopStart.store (deck.getLoopStart(), relaxed);
            f.loopEnd.store (deck.getLoopEnd(), relaxed);
            for (int h = 0; h < DeckPlayer::numHotCues; ++h)
                f.hotCues[(size_t) h].store (deck.getHotCue (h), relaxed);
            f.stemsActive.store (deck.getStems() != nullptr, relaxed);
            f.stemsNumber.store (deckStemsNumbers[d], std::memory_order_release);
            f.trackNumber.store (deckTrackNumbers[d], std::memory_order_release);
        }

        for (size_t s = 0; s < samplePlaying.size(); ++s)
            samplePlaying[s].store (sampler.isPlaying ((int) s), relaxed);

        clockFeedback.bpm.store (clock.getBpm(), relaxed);
        clockFeedback.beats.store (clock.getBeats(), relaxed);
        clockFeedback.valid.store (clock.isValid(), relaxed);
    }
}
