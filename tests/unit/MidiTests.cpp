// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Etapes 18 et 19 : liens MIDI, MIDI Learn, prereglage DDJ-FLX10.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "AudioEngine/AudioEngine.h"
#include "DeckManager/DeckManager.h"
#include "MIDIManager/MidiManager.h"

using Catch::Approx;
using docdj::MidiMapping;

namespace
{
    juce::MidiMessage cc (int channel, int number, int value) { return juce::MidiMessage::controllerEvent (channel, number, value); }
    juce::MidiMessage note (int channel, int number, int velocity)
    {
        return velocity > 0 ? juce::MidiMessage::noteOn (channel, number, (juce::uint8) velocity) : juce::MidiMessage::noteOff (channel, number);
    }

    struct Rig
    {
        juce::ScopedJuceInitialiser_GUI gui;
        juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("docdj-midi-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        docdj::AudioEngine engine;
        docdj::DeckManager decks;
        std::unique_ptr<docdj::MidiManager> midi;

        Rig()
        {
            midi = std::make_unique<docdj::MidiManager> (engine, decks, folder.getChildFile ("midi.xml"));
            midi->setMapping (MidiMapping::ddjFlx10(), false);
        }
        ~Rig()
        {
            midi = nullptr;
            folder.deleteRecursively();
        }
        void send (const juce::MidiMessage& m) { midi->handleMessage (m, true); }
    };
}

TEST_CASE ("MIDI : le préréglage DDJ-FLX10 relie les commandes de la liste officielle", "[midi]")
{
    const auto m = MidiMapping::ddjFlx10();
    bool lsb = false;
    auto control = [&] (int status, int number)
    {
        const auto found = m.find (status, number, lsb);
        return found.empty() ? juce::String() : found[0]->control;
    };
    REQUIRE (control (0x90, 0x0B) == "deck1.play");
    REQUIRE (control (0x91, 0x0B) == "deck2.play");
    REQUIRE (control (0x90, 0x58) == "deck1.sync");
    REQUIRE (control (0x97, 0x03) == "deck1.hotcue4");
    REQUIRE (control (0x99, 0x00) == "deck2.hotcue1");
    REQUIRE (control (0xB1, 0x13) == "mixer.ch2.fader");
    REQUIRE (control (0xB6, 0x1F) == "mixer.crossfader");
    REQUIRE (control (0x94, 0x47) == "fx1.on");
    REQUIRE (control (0x96, 0x46) == "library.loadA");

    REQUIRE (control (0xB0, 0x20) == "deck1.pitch");   // octet de poids faible du tempo
    REQUIRE (lsb);
    REQUIRE (control (0xB0, 0x22) == "deck1.jogScratch");
    REQUIRE_FALSE (lsb);

    // Toutes les commandes du préréglage existent dans le logiciel.
    for (const auto& b : m.bindings)
        REQUIRE (docdj::findMidiControl (b.control) != nullptr);

    // Aller-retour en XML.
    const auto back = MidiMapping::fromXml (*m.toXml());
    REQUIRE (back.bindings.size() == m.bindings.size());
    REQUIRE (back.name == "Pioneer DDJ-FLX10");
}

TEST_CASE ("MIDI : faders 14 bits, jog, boutons et effets du DDJ-FLX10", "[midi]")
{
    Rig rig;
    auto& mixer = rig.engine.getMixerParameters();
    auto& deckA = rig.engine.getDeckControls (0);

    // TEMPO : tout en bas (côté +) = +1, au milieu = 0.
    rig.send (cc (1, 0x00, 0x7F));
    rig.send (cc (1, 0x20, 0x7F));
    REQUIRE (deckA.pitch.load() == Approx (1.0f));
    rig.send (cc (1, 0x00, 0x40));
    rig.send (cc (1, 0x20, 0x00));
    REQUIRE (deckA.pitch.load() == Approx (0.0f).margin (0.001f));

    rig.send (cc (2, 0x13, 0x40));   // fader de la voie 2 à mi-course
    REQUIRE (mixer.channels[1].fader.load() == Approx (0.5f).margin (0.01f));
    rig.send (cc (7, 0x1F, 0x00));   // crossfader à gauche
    REQUIRE (mixer.crossfader.load() == Approx (-1.0f));
    rig.send (cc (7, 0x17, 0x00));   // COLOR de la voie 1 à gauche : passe-bas
    REQUIRE (mixer.channels[0].filter.load() == Approx (-1.0f));

    // Jog : main posée, puis 10 crans dans le sens des aiguilles d'une montre.
    rig.send (note (1, 0x36, 0x7F));
    REQUIRE (deckA.jogTouched.load());
    for (int i = 0; i < 10; ++i)
        rig.send (cc (1, 0x22, 0x41));
    REQUIRE (deckA.jogTurns.load() == Approx (10.0 / docdj::MidiManager::jogTicksPerTurn));
    rig.send (note (1, 0x36, 0));
    REQUIRE_FALSE (deckA.jogTouched.load());

    // Boutons : SYNC, KEY SYNC (Key Lock), CUE casque, effets.
    rig.send (note (1, 0x58, 0x7F));
    REQUIRE (deckA.sync.load());
    rig.send (note (1, 0x58, 0x7F));
    REQUIRE_FALSE (deckA.sync.load());
    rig.send (note (2, 0x65, 0x7F));
    REQUIRE (rig.engine.getDeckControls (1).keyLock.load());
    rig.send (note (1, 0x54, 0x7F));
    REQUIRE (mixer.channels[0].cue.load());

    auto& fx = rig.engine.getFxParameters (0);
    rig.send (note (5, 0x47, 0x7F));
    REQUIRE (fx.on.load());
    rig.send (note (5, 0x24, 0x7F));   // BEAT FX SELECT : REVERB
    REQUIRE (fx.type.load() == docdj::FxParameters::reverb);
    rig.send (note (5, 0x11, 0x7F));   // CH SELECT : CH 2
    REQUIRE (fx.deck.load() == 1);
    rig.send (cc (5, 0x02, 0x7F));
    rig.send (cc (5, 0x22, 0x7F));
    REQUIRE (fx.depth.load() == Approx (1.0f));

    // Stems : ACTIVE PART VOCAL coupe la voix, INST coupe Melody et Bass.
    rig.send (note (1, 0x0E, 0x7F));
    REQUIRE (deckA.stemMute[0].load());
    rig.send (note (1, 0x0F, 0x7F));
    REQUIRE (deckA.stemMute[1].load());
    REQUIRE (deckA.stemMute[2].load());
}

TEST_CASE ("MIDI : parcourir la bibliothèque et charger", "[midi]")
{
    Rig rig;
    int moved = 0, loaded = -1;
    rig.midi->onBrowse = [&] (int delta) { moved += delta; };
    rig.midi->onLoadSelected = [&] (int deck) { loaded = deck; };

    rig.send (cc (7, 0x40, 0x03));   // 3 crans vers le bas
    rig.send (cc (7, 0x40, 0x7F));   // 1 cran vers le haut
    REQUIRE (moved == 2);
    rig.send (note (7, 0x47, 0x7F)); // LOAD Deck 2
    REQUIRE (loaded == 1);
}

TEST_CASE ("MIDI Learn : le prochain message reçu est relié à la commande", "[midi][learn]")
{
    Rig rig;
    MidiMapping empty;
    rig.midi->setMapping (empty, false);

    rig.midi->startLearning ("deck2.cue");
    REQUIRE (rig.midi->getLearningControl() == "deck2.cue");
    rig.send (note (3, 0x21, 0x7F));
    REQUIRE (rig.midi->getLearningControl().isEmpty());

    const auto mapping = rig.midi->getMapping();
    const auto found = mapping.findControl ("deck2.cue");
    REQUIRE (found.size() == 1);
    REQUIRE (found[0]->status == 0x92);
    REQUIRE (found[0]->number == 0x21);

    // Un fader 14 bits ne s'apprend pas sur une note.
    rig.midi->startLearning ("mixer.crossfader");
    rig.send (note (1, 0x10, 0x7F));
    REQUIRE (rig.midi->getLearningControl() == "mixer.crossfader");
    rig.send (cc (1, 0x08, 0x20));
    REQUIRE (rig.midi->getMapping().findControl ("mixer.crossfader").size() == 1);
}
