// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "MIDIManager/MidiManager.h"

namespace docdj
{
    /** Fenêtre MIDI : contrôleurs ouverts, dernier message reçu, préréglage DDJ-FLX10,
        et la liste des commandes avec leur message MIDI ; « Apprendre » relie une commande
        au prochain bouton ou fader touché (MIDI Learn). */
    class MidiComponent final : public juce::Component, private juce::ListBoxModel, private juce::Timer
    {
    public:
        explicit MidiComponent (MidiManager& midi);
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        int getNumRows() override { return (int) visible.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
        void timerCallback() override;
        void filter();

        MidiManager& midi;
        std::vector<MidiControlInfo> visible;
        MidiMapping shown;
        juce::ListBox list { {}, this };
        juce::TextEditor search;
        juce::TextButton learnButton, clearButton, presetButton, emptyButton;
        juce::String devices, lastMessage, learning;

        JUCE_DECLARE_NON_COPYABLE (MidiComponent)
    };
}
