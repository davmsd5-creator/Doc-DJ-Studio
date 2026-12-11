// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/MidiComponent.h"

#include "Core/Text.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    MidiComponent::MidiComponent (MidiManager& manager) : midi (manager)
    {
        list.setColour (juce::ListBox::backgroundColourId, theme::panel);
        list.setRowHeight (22);
        addAndMakeVisible (list);

        search.setTextToShowWhenEmpty (fr ("Chercher une commande (ex. : deck A, hot cue, fader…)"), theme::textSecondary);
        search.onTextChange = [this] { filter(); };
        addAndMakeVisible (search);

        auto setUp = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> f)
        {
            b.setButtonText (text);
            ui::styleButton (b, theme::accent);
            b.onClick = std::move (f);
            addAndMakeVisible (b);
        };
        setUp (learnButton, fr ("Apprendre"), [this]
        {
            const auto row = list.getSelectedRow();
            if (row >= 0 && row < (int) visible.size())
                midi.startLearning (visible[(size_t) row].id);
        });
        setUp (clearButton, fr ("Effacer le lien"), [this]
        {
            const auto row = list.getSelectedRow();
            if (row >= 0 && row < (int) visible.size())
                midi.clearControl (visible[(size_t) row].id);
        });
        setUp (presetButton, fr ("Préréglage DDJ-FLX10"), [this] { midi.setMapping (MidiMapping::ddjFlx10()); });
        setUp (emptyButton, fr ("Tout effacer"), [this]
        {
            MidiMapping empty;
            empty.name = fr ("Vide");
            midi.setMapping (empty);
        });

        filter();
        setSize (760, 560);
        startTimerHz (10);
    }

    void MidiComponent::filter()
    {
        visible.clear();
        const auto words = juce::StringArray::fromTokens (search.getText(), true);
        for (const auto& c : getMidiControls())
        {
            bool ok = true;
            for (const auto& w : words)
                ok = ok && (c.label.containsIgnoreCase (w) || c.id.containsIgnoreCase (w));
            if (ok)
                visible.push_back (c);
        }
        list.updateContent();
        list.repaint();
    }

    void MidiComponent::timerCallback()
    {
        shown = midi.getMapping();
        devices = midi.getOpenInputs().joinIntoString (", ");
        lastMessage = midi.getLastMessage();
        learning = midi.getLearningControl();
        learnButton.setButtonText (learning.isNotEmpty() ? fr ("Annuler") : fr ("Apprendre"));
        learnButton.onClick = [this]
        {
            if (midi.getLearningControl().isNotEmpty())
            {
                midi.cancelLearning();
                return;
            }
            const auto row = list.getSelectedRow();
            if (row >= 0 && row < (int) visible.size())
                midi.startLearning (visible[(size_t) row].id);
        };
        list.repaint();
        repaint (0, 0, getWidth(), 84);
    }

    void MidiComponent::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
    {
        if (row < 0 || row >= (int) visible.size())
            return;
        const auto& c = visible[(size_t) row];
        if (c.id == learning)
            g.fillAll (theme::error.withAlpha (0.35f));
        else if (selected)
            g.fillAll (theme::accent.withAlpha (0.3f));

        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (c.label, 8, 0, width / 2, height, juce::Justification::centredLeft, true);

        juce::StringArray messages;
        for (const auto* b : shown.findControl (c.id))
            messages.add (b->describe());
        g.setColour (messages.isEmpty() ? theme::textSecondary.withAlpha (0.5f) : theme::textSecondary.brighter (0.3f));
        g.drawText (messages.isEmpty() ? fr ("—") : messages.joinIntoString (" / "), width / 2, 0, width / 2 - 8, height,
                    juce::Justification::centredLeft, true);
    }

    void MidiComponent::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);
        auto top = getLocalBounds().reduced (12, 8).removeFromTop (76);
        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (fr ("Contrôleurs : ") + (devices.isNotEmpty() ? devices : fr ("aucun (branchez-le, il sera vu tout seul)")),
                    top.removeFromTop (22), juce::Justification::centredLeft, true);
        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (fr ("Réglage : ") + (shown.name.isNotEmpty() ? shown.name : fr ("aucun")) + fr ("   ·   Dernier message : ")
                        + (lastMessage.isNotEmpty() ? lastMessage : fr ("—")),
                    top.removeFromTop (20), juce::Justification::centredLeft, true);
        if (learning.isNotEmpty())
        {
            g.setColour (theme::error);
            g.drawText (fr ("Touchez sur le contrôleur le bouton ou le fader pour : ") + (findMidiControl (learning) != nullptr ? findMidiControl (learning)->label : learning),
                        top.removeFromTop (20), juce::Justification::centredLeft, true);
        }
    }

    void MidiComponent::resized()
    {
        auto area = getLocalBounds().reduced (12, 8);
        area.removeFromTop (76);
        auto buttons = area.removeFromBottom (30);
        learnButton.setBounds (buttons.removeFromLeft (120).reduced (2));
        clearButton.setBounds (buttons.removeFromLeft (130).reduced (2));
        emptyButton.setBounds (buttons.removeFromRight (120).reduced (2));
        presetButton.setBounds (buttons.removeFromRight (170).reduced (2));
        area.removeFromBottom (6);
        search.setBounds (area.removeFromTop (26));
        area.removeFromTop (6);
        list.setBounds (area);
    }
}
