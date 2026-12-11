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
            setUp (unit.sourceButton, "ENSEMBLE", fr ("Source : tout le deck (ENSEMBLE), la voix seule (VOCAL) ou "
                                                      "l'instrumental seul (INSTRU). VOCAL et INSTRU demandent les stems du deck."),
                   theme::accent, [&p] { p.source = (p.source.load() + 1) % FxParameters::numSources; });
            setUp (unit.onButton, "ON", fr ("Allume ou éteint l'effet (l'écho et la réverbération laissent finir leur traîne)"),
                   juce::Colour (0xff38e08c), [&p] { p.on = ! p.on.load(); });
            setUp (unit.shorter, juce::String::fromUTF8 ("◀"), fr ("Durée plus courte"), theme::accent,
                   [&p] { p.beats = juce::jmax (0.125f, p.beats.load() * 0.5f); });
            setUp (unit.longer, juce::String::fromUTF8 ("▶"), fr ("Durée plus longue"), theme::accent,
                   [&p] { p.beats = juce::jmin (8.0f, p.beats.load() * 2.0f); });
            for (int t = 0; t < 6; ++t)
            {
                setUp (unit.types[(size_t) t], FxParameters::getShortName (t), fr ("Effet ") + FxParameters::getName (t), theme::accent,
                       [&p, t] { p.type = t; });
                unit.types[(size_t) t].getProperties().set ("fontHeight", 10.0f);
            }
            unit.sourceButton.getProperties().set ("fontHeight", 11.0f);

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
            const auto source = p.source.load();
            unit.sourceButton.setButtonText (FxParameters::getSourceName (source));
            const bool stemsReady = services.engine->getDeckState (deck).stemsActive || services.engine->getDeckStems (deck) != nullptr;
            unit.sourceButton.setColour (juce::TextButton::buttonColourId,
                                         source == FxParameters::ensemble ? theme::panelRaised
                                         : (stemsReady ? juce::Colour (0xffff5cc8).withAlpha (0.45f) : theme::error.withAlpha (0.35f)));
            unit.sourceButton.setTooltip (source != FxParameters::ensemble && ! stemsReady
                                              ? fr ("Cette source demande les stems du deck : préparez-les (onglet STEMS).")
                                              : fr ("Source : ENSEMBLE (tout le deck), VOCAL (voix seule) ou INSTRU (instrumental seul)."));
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
            g.setColour (theme::textPrimary);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText ("FX" + juce::String (unit.index + 1), unit.titleArea, juce::Justification::centredLeft, false);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (beatsText (p.beats.load()), unit.beatsArea, juce::Justification::centred, false);
        }
    }

    void EffectsPanel::resized()
    {
        // Les deux unités l'une sous l'autre (colonne centrale, sous le mixer).
        auto area = ui::panelContent (getLocalBounds(), true);
        const auto unitHeight = area.getHeight() / 2;
        for (auto& unit : units)
        {
            auto part = area.removeFromTop (unitHeight).reduced (0, 2);
            const auto rowHeight = juce::jmin (24, (part.getHeight() - 2) / 2);
            auto top = part.removeFromTop (rowHeight);
            unit.titleArea = top.removeFromLeft (30);
            unit.deckButton.setBounds (top.removeFromLeft (26).reduced (1, 0));
            unit.sourceButton.setBounds (top.removeFromLeft (juce::jmax (56, top.getWidth() / 4)).reduced (1, 0));
            unit.onButton.setBounds (top.removeFromLeft (42).reduced (1, 0));
            unit.longer.setBounds (top.removeFromRight (22).reduced (0, 1));
            unit.shorter.setBounds (top.removeFromRight (22).reduced (0, 1));
            unit.beatsArea = top;

            part.removeFromTop (2);
            auto bottom = part.removeFromTop (rowHeight);
            unit.depth.setBounds (bottom.removeFromRight (juce::jmin (30, bottom.getHeight() + 6)));
            const auto w = bottom.getWidth() / 6;
            for (auto& b : unit.types)
                b.setBounds (bottom.removeFromLeft (w).reduced (1, 0));
        }
    }
}
