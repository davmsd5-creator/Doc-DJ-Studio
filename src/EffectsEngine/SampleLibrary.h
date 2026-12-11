// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>

#include "EffectsEngine/SamplerBank.h"

namespace docdj
{
    class AudioEngine;
    class AppSettings;

    /** La banque de samples (thread de l'interface) : plusieurs banques de 8 sons, chaque deck joue
        la banque qu'il a choisie sur ses 8 pads SAMPLER (emplacements 8 × deck + pad du moteur).

        - Import : le fichier est copié dans le dossier « Samples » de l'application, décodé (30 s au
          plus), et son tempo est mesuré s'il dure au moins 4 s (sinon, saisie à la main).
        - Synchro (Deck A, Deck B ou Master, par deck) : le son est étiré au tempo suivi, sans changer
          sa hauteur, en arrière-plan (Signalsmith Stretch) ; le moteur corrige le petit écart restant.
          Le pad part toujours tout de suite : en attendant la version étirée, l'ancienne joue.
        - Tout est gardé dans les réglages (banques, noms, couleurs, volumes, tempos, choix des decks). */
    class SampleLibrary final : private juce::Timer
    {
    public:
        static constexpr int padsPerBank = 8, numDecks = 2;

        struct Slot
        {
            juce::String name;
            juce::String source;          // « builtin:N », chemin d'un fichier, ou vide
            juce::Colour colour { 0xff3dd6ff };
            float volume = 1.0f;          // de 0 à 1
            double bpm = 0.0;             // tempo du son (0 = inconnu : pas de synchro)
            bool isEmpty() const noexcept { return source.isEmpty(); }
        };

        struct Bank
        {
            juce::String name;
            std::array<Slot, padsPerBank> slots;
        };

        SampleLibrary (AudioEngine& engine, AppSettings* settings, juce::File samplesFolder);
        ~SampleLibrary() override;

        int getNumBanks() const noexcept { return (int) banks.size(); }
        const Bank& getBank (int bank) const { return banks[(size_t) juce::jlimit (0, getNumBanks() - 1, bank)]; }
        int addBank (const juce::String& name);
        void renameBank (int bank, const juce::String& name);
        void removeBank (int bank);

        int getDeckBank (int deck) const noexcept { return deckBank[(size_t) juce::jlimit (0, numDecks - 1, deck)]; }
        void setDeckBank (int deck, int bank);
        /** SamplerParameters::Sync : none, deckA, deckB, master. */
        int getDeckSync (int deck) const noexcept { return deckSync[(size_t) juce::jlimit (0, numDecks - 1, deck)]; }
        void setDeckSync (int deck, int sync);

        /** Copie le fichier dans le dossier des samples et le met sur le pad. */
        bool importFile (int bank, int pad, const juce::File& file, juce::String& error);
        void setBuiltIn (int bank, int pad, int builtInIndex);
        void renameSlot (int bank, int pad, const juce::String& name);
        void setSlotColour (int bank, int pad, juce::Colour colour);
        void setSlotVolume (int bank, int pad, float volume);
        void setSlotBpm (int bank, int pad, double bpm);
        void clearSlot (int bank, int pad);

        /** Joue le pad tout de suite (encore = repart du début). */
        void trigger (int deck, int pad);
        bool isPlaying (int deck, int pad) const;
        /** Tempo d'un deck ou du Master tel que la synchro le suit (0 = aucun). */
        double getSyncTempo (int deck) const;

        juce::File getSamplesFolder() const { return folder; }

        /** Étire un son d'un facteur de vitesse (> 1 : plus court), sans changer sa hauteur. */
        static std::shared_ptr<SampleSound> stretch (const SampleSound& original, double speed, double newBpm);
        static juce::StringArray getBuiltInNames();

        /** Appelé quand une banque, un pad ou un choix change (pour redessiner). */
        std::function<void()> onChange;

    private:
        void timerCallback() override;
        void load();
        void save();
        void changed (int bank);
        void pushDeck (int deck);
        std::shared_ptr<const SampleSound> soundFor (const Slot& slot);
        void requestStretch (int deck, int pad, std::shared_ptr<const SampleSound> original, double targetBpm);

        AudioEngine& engine;
        AppSettings* settings;
        juce::File folder;
        std::vector<Bank> banks;
        std::array<int, numDecks> deckBank {};
        std::array<int, numDecks> deckSync {};

        std::map<juce::String, std::shared_ptr<const SampleSound>> decoded;   // source → son d'origine
        struct PadVariant
        {
            std::shared_ptr<const SampleSound> original, current;
            double pendingBpm = 0.0;
        };
        std::array<std::array<PadVariant, padsPerBank>, numDecks> variants;
        juce::ThreadPool stretchPool { 1 };
        std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
        juce::AudioFormatManager formats;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleLibrary)
    };
}
