// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "MIDIManager/MidiManager.h"

#include "AudioEngine/AudioEngine.h"
#include "BPMEngine/BpmMath.h"
#include "DeckManager/DeckManager.h"

namespace docdj
{
    namespace
    {
        /** « deck2.hotcue5 » → deck 1, action « hotcue », numéro 5. */
        struct Parsed
        {
            juce::String group, action;
            int index = -1;   // deck ou voie (0 = A / 1), unité d'effets...
            int number = 0;   // numéro final (hot cue, pad...)
        };

        Parsed parse (const juce::String& id)
        {
            Parsed p;
            p.group = id.upToFirstOccurrenceOf (".", false, false);
            auto rest = id.fromFirstOccurrenceOf (".", false, false);
            const auto digits = p.group.retainCharacters ("0123456789");
            if (digits.isNotEmpty())
            {
                p.index = digits.getIntValue() - 1;
                p.group = p.group.removeCharacters ("0123456789");
            }
            if (p.group == "mixer" && rest.startsWith ("ch"))
            {
                p.index = rest.substring (2, 3).getIntValue() - 1;
                rest = rest.fromFirstOccurrenceOf (".", false, false);
            }
            const auto tail = rest.getLastCharacters (1);
            if (tail.containsOnly ("0123456789") && rest.length() > 1)
            {
                p.number = tail.getIntValue();
                rest = rest.dropLastCharacters (1);
            }
            p.action = rest;
            return p;
        }

        float bipolar (float v) noexcept { return v * 2.0f - 1.0f; }

        bool isDeviceWanted (const juce::String& name)
        {
            return ! name.containsIgnoreCase ("Through") && ! name.containsIgnoreCase ("Midi Through");
        }
    }

    MidiManager::MidiManager (AudioEngine& audioEngine, DeckManager& deckManager, juce::File file)
        : engine (audioEngine), decks (deckManager), mappingFile (std::move (file))
    {
        hadUserMapping = mappingFile.existsAsFile();
        if (hadUserMapping)
            mapping = MidiMapping::load (mappingFile);
        refreshDevices();
        startTimerHz (30);
    }

    MidiManager::~MidiManager()
    {
        stopTimer();
        cancelPendingUpdate();
        for (auto* input : inputs)
            input->stop();
        inputs.clear();
        outputs.clear();
    }

    void MidiManager::refreshDevices()
    {
        juce::StringArray open;
        for (auto* input : inputs)
            open.add (input->getIdentifier());

        bool changed = false;
        for (const auto& device : juce::MidiInput::getAvailableDevices())
        {
            if (open.contains (device.identifier) || ! isDeviceWanted (device.name))
                continue;
            if (auto input = juce::MidiInput::openDevice (device.identifier, this))
            {
                input->start();
                // Un DDJ-FLX10 sans réglage enregistré : son préréglage.
                if (! hadUserMapping && device.name.containsIgnoreCase ("FLX10"))
                {
                    const std::lock_guard guard (lock);
                    mapping = MidiMapping::ddjFlx10();
                }
                inputs.add (std::move (input));
                changed = true;
            }
        }

        juce::StringArray openOutputs;
        for (auto* output : outputs)
            openOutputs.add (output->getIdentifier());
        for (const auto& device : juce::MidiOutput::getAvailableDevices())
            if (! openOutputs.contains (device.identifier) && isDeviceWanted (device.name))
                if (auto output = juce::MidiOutput::openDevice (device.identifier))
                {
                    outputs.add (std::move (output));
                    sentLeds.clear();
                    changed = true;
                }

        if (changed)
            sendChangeMessage();
    }

    juce::StringArray MidiManager::getOpenInputs() const
    {
        juce::StringArray names;
        for (auto* input : inputs)
            names.add (input->getName());
        return names;
    }

    MidiMapping MidiManager::getMapping() const
    {
        const std::lock_guard guard (lock);
        return mapping;
    }

    void MidiManager::setMapping (const MidiMapping& newMapping, bool save)
    {
        {
            const std::lock_guard guard (lock);
            mapping = newMapping;
        }
        if (save)
        {
            newMapping.save (mappingFile);
            hadUserMapping = true;
        }
        sentLeds.clear();
        sendChangeMessage();
    }

    void MidiManager::clearControl (const juce::String& control)
    {
        auto m = getMapping();
        m.unbindControl (control);
        setMapping (m);
    }

    void MidiManager::startLearning (const juce::String& control)
    {
        const std::lock_guard guard (lock);
        learning = control;
    }

    void MidiManager::cancelLearning()
    {
        const std::lock_guard guard (lock);
        learning.clear();
    }

    juce::String MidiManager::getLearningControl() const
    {
        const std::lock_guard guard (lock);
        return learning;
    }

    juce::String MidiManager::getLastMessage() const
    {
        const std::lock_guard guard (lock);
        return lastMessage;
    }

    void MidiManager::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
    {
        handleMessage (message, false);
    }

    void MidiManager::handleMessage (const juce::MidiMessage& message, bool runEventsNow)
    {
        if (! (message.isNoteOnOrOff() || message.isController()))
            return;

        const int channel = message.getChannel() - 1;
        const bool isNote = message.isNoteOnOrOff();
        const int status = (isNote ? 0x90 : 0xB0) | channel;
        const int number = isNote ? message.getNoteNumber() : message.getControllerNumber();
        const int value = isNote ? (message.isNoteOn() ? message.getVelocity() : 0) : message.getControllerValue();

        std::vector<Event> toRun;
        {
            const std::lock_guard guard (lock);
            lastMessage = MidiBinding { status, number }.describe() + juce::String::fromUTF8 (" · ") + juce::String (value);

            // MIDI Learn : le message est relié à la commande attendue (et à elle seule).
            if (learning.isNotEmpty() && (! isNote || value > 0))
            {
                const auto* info = findMidiControl (learning);
                if (info != nullptr && (info->kind != MidiControlKind::absolute14 || ! isNote))
                {
                    mapping.unbindMessage (status, number);
                    mapping.unbindControl (learning);
                    mapping.bind ({ status, number, learning,
                                    value > 64 || value < 32 ? RelativeEncoding::offset64 : RelativeEncoding::twosComplement });
                    mapping.name = juce::String::fromUTF8 ("Personnalisé");
                    learning.clear();
                    juce::MessageManager::callAsync ([this] { setMapping (getMapping()); });
                    return;
                }
            }

            bool isLsb = false;
            for (const auto* binding : mapping.find (status, number, isLsb))
            {
                const auto* info = findMidiControl (binding->control);
                if (info == nullptr)
                    continue;

                float normalised = (float) value / 127.0f;
                if (info->kind == MidiControlKind::absolute14)
                {
                    const auto key = (status << 8) | binding->number;
                    if (! isLsb)
                        msbValues[key] = value;
                    const auto msb = msbValues.count (key) ? msbValues[key] : value;
                    normalised = (float) ((msb << 7) | (isLsb ? value : 0)) / 16383.0f;
                }
                const auto delta = info->kind == MidiControlKind::relative ? decodeRelative (value, binding->encoding) : 0;

                if (! applyContinuous (binding->control, info->kind, normalised, delta))
                    toRun.push_back ({ binding->control, (float) delta, value > 0 });
            }

            if (! runEventsNow)
                for (auto& e : toRun)
                    events.push_back (e);
        }

        if (runEventsNow)
            for (const auto& e : toRun)
                applyEvent (e);
        else if (! toRun.empty())
            triggerAsyncUpdate();
    }

    bool MidiManager::applyContinuous (const juce::String& control, MidiControlKind kind, float v, int delta)
    {
        const auto p = parse (control);
        auto& mixer = engine.getMixerParameters();

        if (p.group == "deck" && p.index >= 0 && p.index < 2)
        {
            auto& c = engine.getDeckControls (p.index);
            if (p.action == "pitch")      { c.pitch = bipolar (v); return true; }
            if (p.action == "jogTouch")   { c.jogTouched = v > 0.0f; return true; }
            if (p.action == "jogScratch") { c.addJogTurns (delta / jogTicksPerTurn); return true; }
            if (p.action == "jogNudge")   { c.addJogTurns (delta / jogTicksPerTurn * 4.0); return true; }
            if (p.action == "stemLevel" && p.number >= 1 && p.number <= 4) { c.stemLevel[(size_t) p.number - 1] = v; return true; }
            if (p.action == "bendDown" || p.action == "bendUp")
            {
                c.bend = v > 0.0f ? (p.action == "bendUp" ? 1.0f : -1.0f) : 0.0f;
                return true;
            }
            return false;
        }

        if (p.group == "mixer")
        {
            if (p.index >= 0 && p.index < 2)
            {
                auto& ch = mixer.channels[(size_t) p.index];
                if (p.action == "fader")  { ch.fader = v; return true; }
                if (p.action == "trim")   { ch.trimDb = bipolar (v) * 12.0f; return true; }
                if (p.action == "hi")     { ch.high = bipolar (v); return true; }
                if (p.action == "mid")    { ch.mid = bipolar (v); return true; }
                if (p.action == "low")    { ch.low = bipolar (v); return true; }
                if (p.action == "filter") { ch.filter = std::abs (bipolar (v)) < 0.02f ? 0.0f : bipolar (v); return true; }
                return false;
            }
            if (p.action == "crossfader") { mixer.crossfader = bipolar (v); return true; }
            if (p.action == "master")     { mixer.master = v; return true; }
            if (p.action == "cueMix")     { mixer.cueMix = bipolar (v); return true; }
            if (p.action == "phones")     { mixer.headphones = v; return true; }
            return false;
        }

        if (p.group == "fx" && p.index >= 0 && p.index < 2 && p.action == "depth")
        {
            engine.getFxParameters (p.index).depth = v;
            return true;
        }
        if (control == "sampler.volume")
        {
            engine.getSamplerParameters().volume = v;
            return true;
        }
        juce::ignoreUnused (kind);
        return false;
    }

    void MidiManager::handleAsyncUpdate()
    {
        std::deque<Event> pending;
        {
            const std::lock_guard guard (lock);
            pending.swap (events);
        }
        for (const auto& e : pending)
            applyEvent (e);
    }

    void MidiManager::applyEvent (const Event& e)
    {
        const auto p = parse (e.control);
        using T = AudioCommand::Type;

        if (p.group == "library")
        {
            if (p.action == "scroll" && onBrowse)
                onBrowse ((int) e.value);
            else if (e.pressed && onLoadSelected && (p.action == "loadA" || p.action == "loadB"))
                onLoadSelected (p.action == "loadA" ? 0 : 1);
            return;
        }

        if (p.group == "deck" && p.index >= 0 && p.index < 2)
        {
            const auto d = p.index;
            auto& c = engine.getDeckControls (d);
            if (p.action == "cue")
            {
                engine.deckCue (d, e.pressed);
                return;
            }
            if (p.action == "jogSearch")
            {
                c.addJogTurns (e.value / jogTicksPerTurn * 20.0);
                return;
            }
            if (! e.pressed)
                return;

            const auto state = engine.getDeckState (d);
            const double loopSizes[] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };
            const double jumps[] = { -1.0, 1.0, -2.0, 2.0, -4.0, 4.0, -8.0, 8.0 };

            if (p.action == "play")              engine.deckPlayPause (d);
            else if (p.action == "start")        engine.deckSeek (d, 0.0);
            else if (p.action == "sync")         c.sync = ! c.sync.load();
            else if (p.action == "master")       engine.getClockParameters().source = (int) (d == 0 ? ClockSource::deckA : ClockSource::deckB);
            else if (p.action == "keylock")      c.keyLock = ! c.keyLock.load();
            else if (p.action == "quantize")     c.quantize = ! c.quantize.load();
            else if (p.action == "pitchReset")   c.pitch = 0.0f;
            else if (p.action == "range")
            {
                const auto& ranges = bpm::pitchRanges;
                size_t next = 0;
                for (size_t i = 0; i < ranges.size(); ++i)
                    if (std::abs (ranges[i] - c.pitchRange.load()) < 0.01)
                        next = (i + 1) % ranges.size();
                c.pitchRange = (float) ranges[next];
            }
            else if (p.action == "hotcue" && p.number >= 1)        engine.deckCommand (T::hotCue, d, 1.0, 0.0, (std::uint64_t) p.number - 1);
            else if (p.action == "hotcueDelete" && p.number >= 1)  engine.deckCommand (T::deleteHotCue, d, 0.0, 0.0, (std::uint64_t) p.number - 1);
            else if (p.action == "loopIn")       engine.deckCommand (T::loopIn, d);
            else if (p.action == "loopOut")      engine.deckCommand (T::loopOut, d);
            else if (p.action == "loopHalve")    engine.deckCommand (T::resizeLoop, d, 0.5);
            else if (p.action == "loopDouble")   engine.deckCommand (T::resizeLoop, d, 2.0);
            else if (p.action == "autoLoop")     engine.deckCommand (state.looping ? T::exitLoop : T::autoLoop, d, 4.0);
            else if (p.action == "reloop")       engine.deckCommand (T::exitLoop, d);
            else if (p.action == "jumpBack")     engine.deckCommand (T::beatJump, d, -4.0);
            else if (p.action == "jumpForward")  engine.deckCommand (T::beatJump, d, 4.0);
            else if (p.action == "beatloop" && p.number >= 1)
                engine.deckCommand (state.looping ? T::exitLoop : T::autoLoop, d, loopSizes[p.number - 1]);
            else if (p.action == "beatjump" && p.number >= 1) engine.deckCommand (T::beatJump, d, jumps[p.number - 1]);
            else if (p.action == "stempad" && p.number >= 1)
            {
                if (onPad)
                    onPad (d, 1, p.number - 1);   // onglet STEMS : VOCAL, MELODY, BASS, ACAPELLA, KICK, HI-HAT, FX, INSTRUMENTAL
                else
                {
                    auto& flag = p.number <= 4 ? c.stemMute[(size_t) p.number - 1] : c.stemSolo[(size_t) p.number - 5];
                    flag = ! flag.load();
                }
            }
            else if (p.action == "samplerpad" && p.number >= 1)
            {
                if (onPad)
                    onPad (d, 3, p.number - 1);   // banque de samples choisie par ce deck
                else
                    engine.triggerSample (d * 8 + p.number - 1, true);
            }
            else if (p.action == "partDrums")    c.stemMute[3] = ! c.stemMute[3].load();
            else if (p.action == "partVocal")    c.stemMute[0] = ! c.stemMute[0].load();
            else if (p.action == "partInst")
            {
                const bool mute = ! c.stemMute[1].load();
                c.stemMute[1] = mute;
                c.stemMute[2] = mute;
            }
            return;
        }

        if (! e.pressed)
            return;

        if (p.group == "mixer" && p.index >= 0 && p.index < 2 && p.action == "cue")
        {
            auto& ch = engine.getMixerParameters().channels[(size_t) p.index];
            ch.cue = ! ch.cue.load();
        }
        else if (p.group == "fx" && p.index >= 0 && p.index < 2)
        {
            auto& fx = engine.getFxParameters (p.index);
            if (p.action == "on")             fx.on = ! fx.on.load();
            else if (p.action == "beatsDown") fx.beats = juce::jmax (0.125f, fx.beats.load() * 0.5f);
            else if (p.action == "beatsUp")   fx.beats = juce::jmin (8.0f, fx.beats.load() * 2.0f);
            else if (p.action == "deckA")     fx.deck = 0;
            else if (p.action == "deckB")     fx.deck = 1;
            else if (p.action.startsWith ("type"))
                for (int t = 0; t < FxParameters::numTypes; ++t)
                    if (p.action.substring (4).equalsIgnoreCase (FxParameters::getName (t)))
                        fx.type = t;
        }
        else if (p.group == "sampler" && p.action == "pad" && p.number >= 1)
            engine.triggerSample (p.number - 1, true);
        else if (e.control == "clock.tap")
            engine.clockCommand (AudioCommand::Type::clockAlignBeat);
    }

    void MidiManager::timerCallback()
    {
        if (++ticks % 60 == 0)
            refreshDevices();
        sendFeedback();
    }

    void MidiManager::sendFeedback()
    {
        if (outputs.isEmpty())
            return;

        const auto m = getMapping();
        std::array<DeckPlaybackState, 2> states { engine.getDeckState (0), engine.getDeckState (1) };

        for (const auto& b : m.bindings)
        {
            if (! b.isNote())
                continue;
            const auto p = parse (b.control);
            int lit = -1;
            if (p.group == "deck" && p.index >= 0 && p.index < 2)
            {
                const auto& s = states[(size_t) p.index];
                const auto& c = engine.getDeckControls (p.index);
                if (p.action == "play")          lit = s.playing;
                else if (p.action == "cue")      lit = s.hasTrack && ! s.playing && std::abs (s.position - s.cuePoint) < 0.02;
                else if (p.action == "sync")     lit = c.sync.load();
                else if (p.action == "master")   lit = s.syncStatus == SyncStatus::master;
                else if (p.action == "keylock")  lit = c.keyLock.load();
                else if (p.action == "quantize") lit = c.quantize.load();
                else if (p.action == "autoLoop" || p.action == "reloop") lit = s.looping;
                else if (p.action == "hotcue" && p.number >= 1) lit = s.hasTrack && s.hotCues[(size_t) p.number - 1] >= 0.0;
                else if (p.action == "stempad" && p.number >= 1 && isPadOn) lit = s.stemsActive && isPadOn (p.index, 1, p.number - 1);
                else if (p.action == "samplerpad" && p.number >= 1) lit = engine.getSample (p.index * 8 + p.number - 1) != nullptr;
                else if (p.action == "partVocal") lit = s.stemsActive && ! c.stemMute[0].load();
                else if (p.action == "partDrums") lit = s.stemsActive && ! c.stemMute[3].load();
                else if (p.action == "partInst")  lit = s.stemsActive && ! c.stemMute[1].load();
            }
            else if (p.group == "mixer" && p.index >= 0 && p.index < 2 && p.action == "cue")
                lit = engine.getMixerParameters().channels[(size_t) p.index].cue.load();
            else if (p.group == "fx" && p.index >= 0 && p.index < 2 && p.action == "on")
                lit = engine.getFxParameters (p.index).on.load();
            else if (p.group == "sampler" && p.action == "pad" && p.number >= 1)
                lit = engine.getSample (p.number - 1) != nullptr ? 1 : 0;

            if (lit < 0)
                continue;
            const auto key = (b.status << 8) | b.number;
            const auto value = lit ? 0x7F : 0x00;
            if (auto it = sentLeds.find (key); it != sentLeds.end() && it->second == value)
                continue;
            sentLeds[key] = value;
            const auto message = juce::MidiMessage::noteOn (b.channel() + 1, b.number, (juce::uint8) value);
            for (auto* output : outputs)
                output->sendMessageNow (message);
        }
    }
}
