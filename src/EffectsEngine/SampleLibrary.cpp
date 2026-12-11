// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "EffectsEngine/SampleLibrary.h"

#include <cmath>

#include "AudioEngine/AudioEngine.h"
#include "Settings/AppSettings.h"
#include "TrackAnalyzer/TrackAnalyzer.h"

#if defined(__GNUC__) && ! defined(__clang__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wshadow"
#endif
#include <signalsmith-stretch/signalsmith-stretch.h>
#if defined(__GNUC__) && ! defined(__clang__)
 #pragma GCC diagnostic pop
#endif

namespace docdj
{
    namespace
    {
        const juce::Colour defaultColours[] = { juce::Colour (0xffff4d4d), juce::Colour (0xffff9b3d), juce::Colour (0xffffd93d),
                                                juce::Colour (0xff4cd964), juce::Colour (0xff3dd6ff), juce::Colour (0xff4d7cff),
                                                juce::Colour (0xffa45cff), juce::Colour (0xffff5cc8) };
        constexpr double maxSeconds = 30.0, minSecondsForTempo = 4.0, stretchTolerance = 0.005;
    }

    std::shared_ptr<SampleSound> SampleLibrary::stretch (const SampleSound& original, double speed, double newBpm)
    {
        const auto inLength = original.audio.getNumSamples();
        const auto outLength = juce::jmax (1, (int) std::round (inLength / speed));
        signalsmith::stretch::SignalsmithStretch<float> stretcher;
        stretcher.presetDefault (2, (float) original.sampleRate);
        const auto seek = juce::jmin (inLength, (int) stretcher.outputSeekLength ((float) speed));

        // Entrée complétée de silence : la fin du son sort elle aussi.
        juce::AudioBuffer<float> input (2, inLength + seek);
        input.clear();
        for (int c = 0; c < 2; ++c)
            input.copyFrom (c, 0, original.audio, juce::jmin (c, original.audio.getNumChannels() - 1), 0, inLength);

        auto result = std::make_shared<SampleSound>();
        result->audio.setSize (2, outLength);
        result->sampleRate = original.sampleRate;
        result->name = original.name;
        result->bpm = newBpm;

        float* ins[2] = { input.getWritePointer (0), input.getWritePointer (1) };
        stretcher.outputSeek (ins, seek);
        float* rest[2] = { ins[0] + seek, ins[1] + seek };
        float* outs[2] = { result->audio.getWritePointer (0), result->audio.getWritePointer (1) };
        stretcher.process (rest, inLength, outs, outLength);
        return result;
    }

    SampleLibrary::SampleLibrary (AudioEngine& audioEngine, AppSettings* appSettings, juce::File samplesFolder)
        : engine (audioEngine), settings (appSettings), folder (std::move (samplesFolder))
    {
        formats.registerBasicFormats();
        load();
        for (int d = 0; d < numDecks; ++d)
            pushDeck (d);
        startTimer (300);
    }

    SampleLibrary::~SampleLibrary()
    {
        *alive = false;
        stopTimer();
        stretchPool.removeAllJobs (true, 10000);
    }

    juce::StringArray SampleLibrary::getBuiltInNames()
    {
        return { "HORN", "SIREN", "LASER", "BOOM", "RISER", "SCRATCH", "CLAP", "DROP" };
    }

    // ------------------------------------------------------------------ banques

    int SampleLibrary::addBank (const juce::String& name)
    {
        Bank bank;
        bank.name = name.isNotEmpty() ? name : juce::String::fromUTF8 ("Banque ") + juce::String (getNumBanks() + 1);
        for (size_t i = 0; i < bank.slots.size(); ++i)
            bank.slots[i].colour = defaultColours[i];
        banks.push_back (std::move (bank));
        save();
        if (onChange)
            onChange();
        return getNumBanks() - 1;
    }

    void SampleLibrary::renameBank (int bank, const juce::String& name)
    {
        if (bank < 0 || bank >= getNumBanks() || name.trim().isEmpty())
            return;
        banks[(size_t) bank].name = name.trim();
        changed (-1);
    }

    void SampleLibrary::removeBank (int bank)
    {
        if (bank < 0 || bank >= getNumBanks() || getNumBanks() <= 1)
            return;
        banks.erase (banks.begin() + bank);
        for (auto& b : deckBank)
            if (b >= bank)
                b = juce::jmax (0, b - 1);
        for (int d = 0; d < numDecks; ++d)
            pushDeck (d);
        changed (-1);
    }

    void SampleLibrary::setDeckBank (int deck, int bank)
    {
        deck = juce::jlimit (0, numDecks - 1, deck);
        deckBank[(size_t) deck] = juce::jlimit (0, getNumBanks() - 1, bank);
        pushDeck (deck);
        changed (-1);
    }

    void SampleLibrary::setDeckSync (int deck, int sync)
    {
        deck = juce::jlimit (0, numDecks - 1, deck);
        deckSync[(size_t) deck] = juce::jlimit (0, (int) SamplerParameters::master, sync);
        pushDeck (deck);
        changed (-1);
    }

    // ------------------------------------------------------------------ pads

    bool SampleLibrary::importFile (int bank, int pad, const juce::File& file, juce::String& error)
    {
        if (bank < 0 || bank >= getNumBanks() || pad < 0 || pad >= padsPerBank)
            return false;
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr)
        {
            error = juce::String::fromUTF8 ("Format audio non reconnu : ") + file.getFileName();
            return false;
        }
        reader.reset();

        // Copie dans le dossier de l'application : le sample reste là même si l'original bouge.
        folder.createDirectory();
        auto copy = folder.getChildFile (file.getFileName());
        if (file != copy)
        {
            if (copy.existsAsFile() && copy.getSize() != file.getSize())
                copy = folder.getNonexistentChildFile (file.getFileNameWithoutExtension(), file.getFileExtension(), false);
            if (! copy.existsAsFile() && ! file.copyFileTo (copy))
            {
                error = juce::String::fromUTF8 ("Copie impossible dans ") + folder.getFullPathName();
                return false;
            }
        }

        auto& slot = banks[(size_t) bank].slots[(size_t) pad];
        slot.source = copy.getFullPathName();
        slot.name = file.getFileNameWithoutExtension().substring (0, 16);
        slot.bpm = 0.0;
        decoded.erase (slot.source);
        if (const auto sound = soundFor (slot))
        {
            const auto seconds = sound->audio.getNumSamples() / sound->sampleRate;
            if (seconds >= minSecondsForTempo)
                slot.bpm = analyzeTrack (sound->audio, sound->sampleRate).bpm;
        }
        changed (bank);
        return true;
    }

    void SampleLibrary::setBuiltIn (int bank, int pad, int builtInIndex)
    {
        if (bank < 0 || bank >= getNumBanks() || pad < 0 || pad >= padsPerBank)
            return;
        auto& slot = banks[(size_t) bank].slots[(size_t) pad];
        slot.source = "builtin:" + juce::String (juce::jlimit (0, 7, builtInIndex));
        slot.name = getBuiltInNames()[juce::jlimit (0, 7, builtInIndex)];
        slot.bpm = 0.0;
        changed (bank);
    }

    void SampleLibrary::renameSlot (int bank, int pad, const juce::String& name)
    {
        if (bank >= 0 && bank < getNumBanks() && pad >= 0 && pad < padsPerBank && name.trim().isNotEmpty())
        {
            banks[(size_t) bank].slots[(size_t) pad].name = name.trim().substring (0, 24);
            changed (-1);
        }
    }

    void SampleLibrary::setSlotColour (int bank, int pad, juce::Colour colour)
    {
        if (bank >= 0 && bank < getNumBanks() && pad >= 0 && pad < padsPerBank)
        {
            banks[(size_t) bank].slots[(size_t) pad].colour = colour;
            changed (-1);
        }
    }

    void SampleLibrary::setSlotVolume (int bank, int pad, float volume)
    {
        if (bank < 0 || bank >= getNumBanks() || pad < 0 || pad >= padsPerBank)
            return;
        banks[(size_t) bank].slots[(size_t) pad].volume = juce::jlimit (0.0f, 1.0f, volume);
        for (int d = 0; d < numDecks; ++d)
            if (deckBank[(size_t) d] == bank)
                engine.getSamplerParameters().slotVolume[(size_t) (d * padsPerBank + pad)] = juce::jlimit (0.0f, 1.0f, volume);
        save();
    }

    void SampleLibrary::setSlotBpm (int bank, int pad, double bpm)
    {
        if (bank >= 0 && bank < getNumBanks() && pad >= 0 && pad < padsPerBank)
        {
            banks[(size_t) bank].slots[(size_t) pad].bpm = bpm > 0.0 ? juce::jlimit (40.0, 250.0, bpm) : 0.0;
            decoded.erase (banks[(size_t) bank].slots[(size_t) pad].source);
            changed (bank);
        }
    }

    void SampleLibrary::clearSlot (int bank, int pad)
    {
        if (bank < 0 || bank >= getNumBanks() || pad < 0 || pad >= padsPerBank)
            return;
        auto& slot = banks[(size_t) bank].slots[(size_t) pad];
        slot.source.clear();
        slot.name.clear();
        slot.bpm = 0.0;
        changed (bank);
    }

    void SampleLibrary::trigger (int deck, int pad)
    {
        if (deck >= 0 && deck < numDecks && pad >= 0 && pad < padsPerBank)
            engine.triggerSample (deck * padsPerBank + pad, true);
    }

    bool SampleLibrary::isPlaying (int deck, int pad) const
    {
        return deck >= 0 && deck < numDecks && pad >= 0 && pad < padsPerBank && engine.isSamplePlaying (deck * padsPerBank + pad);
    }

    double SampleLibrary::getSyncTempo (int deck) const
    {
        switch (getDeckSync (deck))
        {
            case SamplerParameters::deckA:
            case SamplerParameters::deckB:
            {
                const auto state = engine.getDeckState (getDeckSync (deck) - 1);
                return state.hasTrack ? state.bpm : 0.0;
            }
            case SamplerParameters::master:
                return engine.getClockFeedback().valid.load() ? engine.getClockFeedback().bpm.load() : 0.0;
            default:
                return 0.0;
        }
    }

    // ------------------------------------------------------------------ moteur

    std::shared_ptr<const SampleSound> SampleLibrary::soundFor (const Slot& slot)
    {
        if (slot.isEmpty())
            return {};
        if (const auto it = decoded.find (slot.source); it != decoded.end())
            return it->second;

        std::shared_ptr<SampleSound> sound;
        if (slot.source.startsWith ("builtin:"))
            sound = makeBuiltInSample (slot.source.fromFirstOccurrenceOf ("builtin:", false, false).getIntValue());
        else if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (juce::File (slot.source))); reader != nullptr)
        {
            sound = std::make_shared<SampleSound>();
            const auto length = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (maxSeconds * reader->sampleRate));
            sound->audio.setSize (2, length);
            reader->read (&sound->audio, 0, length, 0, true, true);
            sound->sampleRate = reader->sampleRate;
        }
        if (sound == nullptr)
            return {};
        sound->name = slot.name;
        sound->bpm = slot.bpm;
        decoded[slot.source] = sound;
        return sound;
    }

    void SampleLibrary::pushDeck (int deck)
    {
        auto& params = engine.getSamplerParameters();
        const auto& bank = getBank (deckBank[(size_t) deck]);
        for (int pad = 0; pad < padsPerBank; ++pad)
        {
            const auto& slot = bank.slots[(size_t) pad];
            const auto index = (size_t) (deck * padsPerBank + pad);
            auto sound = soundFor (slot);
            auto& variant = variants[(size_t) deck][(size_t) pad];
            if (variant.original != sound)
            {
                variant.original = sound;
                variant.current = sound;
                variant.pendingBpm = 0.0;
                engine.setSample ((int) index, sound);
            }
            params.slotVolume[index] = slot.volume;
            params.slotSync[index] = deckSync[(size_t) deck];
        }
    }

    void SampleLibrary::requestStretch (int deck, int pad, std::shared_ptr<const SampleSound> original, double targetBpm)
    {
        auto& variant = variants[(size_t) deck][(size_t) pad];
        variant.pendingBpm = targetBpm;
        auto flag = alive;
        stretchPool.addJob ([this, flag, deck, pad, original, targetBpm]
        {
            auto stretched = stretch (*original, targetBpm / original->bpm, targetBpm);
            juce::MessageManager::callAsync ([this, flag, deck, pad, original, stretched = std::move (stretched)]
            {
                if (! *flag)
                    return;
                auto& v = variants[(size_t) deck][(size_t) pad];
                if (v.original != original)
                    return;   // le pad a changé de son entre-temps
                v.current = stretched;
                v.pendingBpm = 0.0;
                engine.setSample (deck * padsPerBank + pad, stretched);
            });
        });
    }

    void SampleLibrary::timerCallback()
    {
        // Synchro : chaque son au tempo de sa référence, à 0,5 % près (le moteur corrige le reste).
        for (int deck = 0; deck < numDecks; ++deck)
        {
            const auto target = getDeckSync (deck) != SamplerParameters::none ? getSyncTempo (deck) : 0.0;
            for (int pad = 0; pad < padsPerBank; ++pad)
            {
                auto& v = variants[(size_t) deck][(size_t) pad];
                if (v.original == nullptr || v.original->bpm <= 0.0 || v.pendingBpm > 0.0)
                    continue;
                const auto wanted = target > 0.0 ? target : v.original->bpm;
                if (std::abs (v.current->bpm / wanted - 1.0) <= stretchTolerance)
                    continue;
                if (std::abs (v.original->bpm / wanted - 1.0) <= stretchTolerance)
                {
                    v.current = v.original;
                    engine.setSample (deck * padsPerBank + pad, v.original);
                }
                else if (wanted / v.original->bpm >= 0.5 && wanted / v.original->bpm <= 2.0)
                    requestStretch (deck, pad, v.original, wanted);
            }
        }
    }

    // ------------------------------------------------------------------ sauvegarde

    void SampleLibrary::changed (int bank)
    {
        for (int d = 0; d < numDecks; ++d)
            if (bank < 0 || deckBank[(size_t) d] == bank)
                pushDeck (d);
        save();
        if (onChange)
            onChange();
    }

    void SampleLibrary::load()
    {
        banks.clear();
        if (settings != nullptr)
        {
            const auto json = juce::JSON::parse (settings->getString ("sampler.v2"));
            if (auto* list = json["banks"].getArray())
                for (const auto& b : *list)
                {
                    Bank bank;
                    bank.name = b["name"].toString();
                    if (auto* slots = b["slots"].getArray())
                        for (int i = 0; i < juce::jmin (padsPerBank, slots->size()); ++i)
                        {
                            const auto& s = slots->getReference (i);
                            auto& slot = bank.slots[(size_t) i];
                            slot.name = s["name"].toString();
                            slot.source = s["source"].toString();
                            slot.colour = juce::Colour::fromString (s["colour"].toString().isNotEmpty() ? s["colour"].toString()
                                                                                                       : defaultColours[i].toString());
                            slot.volume = s.hasProperty ("volume") ? (float) (double) s["volume"] : 1.0f;
                            slot.bpm = (double) s["bpm"];
                        }
                    banks.push_back (std::move (bank));
                }
            auto read = [] (const juce::var& list, int index)
            {
                const auto* array = list.getArray();
                return array != nullptr && index < array->size() ? (int) array->getReference (index) : 0;
            };
            for (int d = 0; d < numDecks; ++d)
            {
                deckBank[(size_t) d] = read (json["deckBank"], d);
                deckSync[(size_t) d] = read (json["deckSync"], d);
            }
        }

        if (banks.empty())
        {
            // Première banque : les 8 sons de départ (ou les sons choisis dans la version 1.0).
            Bank bank;
            bank.name = juce::String::fromUTF8 ("Banque 1");
            for (int i = 0; i < padsPerBank; ++i)
            {
                auto& slot = bank.slots[(size_t) i];
                slot.colour = defaultColours[i];
                auto old = settings != nullptr ? settings->getString ("sampler.slot" + juce::String (i)) : juce::String();
                if (old.isEmpty())
                    old = "builtin:" + juce::String (i);
                if (old != "none")
                {
                    slot.source = old;
                    slot.name = old.startsWith ("builtin:") ? getBuiltInNames()[old.getTrailingIntValue()]
                                                            : juce::File (old).getFileNameWithoutExtension().substring (0, 16);
                }
            }
            banks.push_back (std::move (bank));
        }
        for (auto& b : deckBank)
            b = juce::jlimit (0, getNumBanks() - 1, b);
        for (auto& s : deckSync)
            s = juce::jlimit (0, (int) SamplerParameters::master, s);
    }

    void SampleLibrary::save()
    {
        if (settings == nullptr)
            return;
        juce::Array<juce::var> list;
        for (const auto& bank : banks)
        {
            auto* b = new juce::DynamicObject();
            b->setProperty ("name", bank.name);
            juce::Array<juce::var> slots;
            for (const auto& slot : bank.slots)
            {
                auto* s = new juce::DynamicObject();
                s->setProperty ("name", slot.name);
                s->setProperty ("source", slot.source);
                s->setProperty ("colour", slot.colour.toString());
                s->setProperty ("volume", slot.volume);
                s->setProperty ("bpm", slot.bpm);
                slots.add (juce::var (s));
            }
            b->setProperty ("slots", slots);
            list.add (juce::var (b));
        }
        auto* root = new juce::DynamicObject();
        root->setProperty ("banks", list);
        root->setProperty ("deckBank", juce::Array<juce::var> { deckBank[0], deckBank[1] });
        root->setProperty ("deckSync", juce::Array<juce::var> { deckSync[0], deckSync[1] });
        settings->setString ("sampler.v2", juce::JSON::toString (juce::var (root), true));
        settings->save();
    }
}
