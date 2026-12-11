// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/EffectsPanel.h"

#include "AudioEngine/AudioEngine.h"
#include "Core/Text.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    namespace
    {
        juce::String beatsText (float beats)
        {
            if (beats < 1.0f)
                return "1/" + juce::String (juce::roundToInt (1.0f / beats));
            return juce::String (juce::roundToInt (beats));
        }
    }

    EffectsPanel::EffectsPanel (AppServices& appServices) : services (appServices)
    {
        for (int u = 0; u < 2; ++u)
        {
            auto& unit = units[(size_t) u];
            unit.index = u;
            auto& p = services.engine->getFxParameters (u);

            auto setUp = [this] (juce::TextButton& b, const juce::String& text, const juce::String& tip, juce::Colour on,
                                 std::function<void()> click)
            {
                b.setButtonText (text);
                b.setTooltip (tip);
                ui::styleButton (b, on);
                b.onClick = std::move (click);
                addAndMakeVisible (b);
            };

            setUp (unit.deckButton, "A", fr ("Voie traitée : Deck A ou Deck B"), theme::accent,
                   [&p] { p.deck = p.deck.load() == 0 ? 1 : 0; });
            setUp (unit.onButton, "ON", fr ("Allume ou éteint l'effet (l'écho et la réverbération laissent finir leur traîne)"),
                   juce::Colour (0xff38e08c), [&p] { p.on = ! p.on.load(); });
            setUp (unit.shorter, juce::String::fromUTF8 ("◀"), fr ("Durée plus courte"), theme::accent,
                   [&p] { p.beats = juce::jmax (0.125f, p.beats.load() * 0.5f); });
            setUp (unit.longer, juce::String::fromUTF8 ("▶"), fr ("Durée plus longue"), theme::accent,
                   [&p] { p.beats = juce::jmin (8.0f, p.beats.load() * 2.0f); });
            for (int t = 0; t < 6; ++t)
                setUp (unit.types[(size_t) t], FxParameters::getName (t), fr ("Choisir l'effet"), theme::accent,
                       [&p, t] { p.type = t; });

            unit.depth.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            unit.depth.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            unit.depth.setRange (0.0, 1.0);
            unit.depth.setValue (p.depth.load(), juce::dontSendNotification);
            unit.depth.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            unit.depth.setColour (juce::Slider::rotarySliderFillColourId, theme::accent);
            unit.depth.setTooltip (fr ("Dosage de l'effet"));
            unit.depth.onValueChange = [&p, &unit] { p.depth = (float) unit.depth.getValue(); };
            addAndMakeVisible (unit.depth);
        }
        startTimerHz (15);
    }

    void EffectsPanel::timerCallback()
    {
        for (auto& unit : units)
        {
            auto& p = services.engine->getFxParameters (unit.index);
            const auto deck = p.deck.load();
            unit.deckButton.setButtonText (deck == 0 ? "A" : "B");
            unit.deckButton.setColour (juce::TextButton::buttonColourId, (deck == 0 ? theme::deckA : theme::deckB).withAlpha (0.35f));
            unit.onButton.setToggleState (p.on.load(), juce::dontSendNotification);
            for (int t = 0; t < 6; ++t)
                unit.types[(size_t) t].setToggleState (p.type.load() == t, juce::dontSendNotification);
            if (! unit.depth.isMouseButtonDown())
                unit.depth.setValue (p.depth.load(), juce::dontSendNotification);
        }
        repaint();
    }

    void EffectsPanel::paint (juce::Graphics& g)
    {
        ui::paintPanel (g, getLocalBounds(), theme::neutral, fr ("EFFETS"));
        for (auto& unit : units)
        {
            auto& p = services.engine->getFxParameters (unit.index);
            const auto state = services.engine->getDeckState (p.deck.load());
            g.setColour (theme::textPrimary);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText ("FX " + juce::String (unit.index + 1), unit.titleArea, juce::Justification::centredLeft, false);

            auto beats = unit.beatsArea;
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawText (beatsText (p.beats.load()), beats.removeFromTop (beats.getHeight() / 2 + 4), juce::Justification::centredBottom, false);
            g.setColour (theme::textSecondary);
            g.setFont (juce::FontOptions (10.5f));
            g.drawText (fr ("temps · ") + (state.bpm > 0.0 ? juce::String (state.bpm, 1) : juce::String ("120")) + " BPM",
                        beats, juce::Justification::centredTop, false);
        }
    }

    void EffectsPanel::resized()
    {
        auto area = ui::panelContent (getLocalBounds(), true);
        const auto unitWidth = area.getWidth() / 2;
        for (auto& unit : units)
        {
            auto part = area.removeFromLeft (unitWidth).reduced (4, 0);
            auto top = part.removeFromTop (juce::jmin (24, part.getHeight() / 2));
            unit.titleArea = top.removeFromLeft (34);
            unit.deckButton.setBounds (top.removeFromLeft (30).reduced (1, 0));
            top.removeFromLeft (4);
            const auto w = top.getWidth() / 6;
            for (auto& b : unit.types)
                b.setBounds (top.removeFromLeft (w).reduced (1, 0));

            part.removeFromTop (4);
            unit.onButton.setBounds (part.removeFromLeft (64).reduced (1, 0));
            part.removeFromLeft (6);
            unit.depth.setBounds (part.removeFromLeft (juce::jmin (part.getHeight(), 48)));
            part.removeFromLeft (6);
            unit.shorter.setBounds (part.removeFromLeft (28).withSizeKeepingCentre (28, 24));
            unit.beatsArea = part.removeFromLeft (110);
            unit.longer.setBounds (part.removeFromLeft (28).withSizeKeepingCentre (28, 24));
        }
    }
}
