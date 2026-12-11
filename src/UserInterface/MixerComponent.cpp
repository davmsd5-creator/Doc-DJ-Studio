// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/MixerComponent.h"
#include "UserInterface/Theme.h"
#include "Core/Text.h"

#include <cmath>

namespace docdj
{
    namespace
    {
        constexpr float meterFloorDb = -48.0f;

        /** Hauteur de barre (0 à 1) pour un niveau crête : échelle en dB de -48 à 0. */
        float meterProportion (float peak)
        {
            if (peak <= 0.0f)
                return 0.0f;

            const auto decibels = 20.0f * std::log10 (peak);
            return juce::jlimit (0.0f, 1.0f, (decibels - meterFloorDb) / -meterFloorDb);
        }

        /** Un réglage modifié ailleurs (MIDI...) : le bouton suit, sauf si on le tient à la souris. */
        void follow (juce::Slider& slider, float value)
        {
            if (! slider.isMouseButtonDown() && std::abs (slider.getValue() - (double) value) > 1.0e-4)
                slider.setValue (value, juce::dontSendNotification);
        }
    }

    MixerComponent::MixerComponent (AudioEngine& audioEngine)
        : engine (audioEngine),
          parameters (audioEngine.getMixerParameters())
    {
        setUpChannel (0, theme::deckA);
        setUpChannel (1, theme::deckB);

        setUpKnob (master, fr ("Volume Master (double-clic : 0 dB)"), 0.0, 1.0, parameters.master.load(),
                   theme::neutral, false, [this] (float v) { parameters.master = v; });
        master.setDoubleClickReturnValue (true, 1.0);

        setUpKnob (cueMix, fr ("Casque : CUE ↔ Master (à gauche, seulement les voies en CUE)"), -1.0, 1.0,
                   parameters.cueMix.load(), theme::neutral, true, [this] (float v) { parameters.cueMix = v; });
        cueMix.setDoubleClickReturnValue (true, -1.0);

        setUpKnob (headphones, fr ("Volume du casque"), 0.0, 1.0, parameters.headphones.load(),
                   theme::neutral, false, [this] (float v) { parameters.headphones = v; });
        headphones.setDoubleClickReturnValue (true, 0.7);

        crossfader.setSliderStyle (juce::Slider::LinearHorizontal);
        crossfader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        crossfader.setRange (-1.0, 1.0);
        crossfader.setValue (parameters.crossfader.load(), juce::dontSendNotification);
        crossfader.setDoubleClickReturnValue (true, 0.0);
        crossfader.setTooltip (fr ("Crossfader : Deck A à gauche, Deck B à droite (double-clic : centre)"));
        crossfader.onValueChange = [this] { parameters.crossfader = (float) crossfader.getValue(); };
        addAndMakeVisible (crossfader);

        curveButton.setTooltip (fr ("Courbe du crossfader : douce pour mixer, franche pour scratcher"));
        curveButton.onClick = [this]
        {
            const auto scratch = (CrossfaderCurve) parameters.crossfaderCurve.load() == CrossfaderCurve::scratch;
            parameters.crossfaderCurve = (int) (scratch ? CrossfaderCurve::smooth : CrossfaderCurve::scratch);
            updateCurveButton();
        };
        addAndMakeVisible (curveButton);
        updateCurveButton();

        startTimerHz (15);
    }

    MixerComponent::~MixerComponent()
    {
        stopTimer();
    }

    void MixerComponent::setUpKnob (juce::Slider& knob, const juce::String& tooltip, double min, double max,
                                    double initial, juce::Colour colour, bool bipolar, std::function<void (float)> onChange)
    {
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        knob.setRange (min, max);
        knob.setValue (initial, juce::dontSendNotification);
        knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        knob.setMouseDragSensitivity (180);
        knob.setColour (juce::Slider::rotarySliderFillColourId, colour);
        knob.getProperties().set ("bipolar", bipolar);
        knob.setTooltip (tooltip);
        knob.onValueChange = [&knob, change = std::move (onChange)] { change ((float) knob.getValue()); };
        addAndMakeVisible (knob);
    }

    void MixerComponent::setUpChannel (int index, juce::Colour colour)
    {
        auto& controls = channels[(size_t) index];
        auto& channel = parameters.channels[(size_t) index];
        const auto deck = juce::String (index == 0 ? "A" : "B");

        setUpKnob (controls.trim, fr ("Gain d'entrée du deck ") + deck + fr (", de -12 à +12 dB (double-clic : 0 dB)"),
                   -12.0, 12.0, channel.trimDb.load(), colour, true, [&channel] (float v) { channel.trimDb = v; });
        setUpKnob (controls.high, fr ("Aigus du deck ") + deck + fr (" : à gauche coupés, à droite +6 dB"),
                   -1.0, 1.0, channel.high.load(), colour, true, [&channel] (float v) { channel.high = v; });
        setUpKnob (controls.mid, fr ("Médiums du deck ") + deck + fr (" : à gauche coupés, à droite +6 dB"),
                   -1.0, 1.0, channel.mid.load(), colour, true, [&channel] (float v) { channel.mid = v; });
        setUpKnob (controls.low, fr ("Graves du deck ") + deck + fr (" : à gauche coupés, à droite +6 dB"),
                   -1.0, 1.0, channel.low.load(), colour, true, [&channel] (float v) { channel.low = v; });
        setUpKnob (controls.filter, fr ("Filtre du deck ") + deck + fr (" : à gauche passe-bas, à droite passe-haut"),
                   -1.0, 1.0, channel.filter.load(), colour, true, [&channel] (float v) { channel.filter = v; });

        for (auto* knob : { &controls.trim, &controls.high, &controls.mid, &controls.low, &controls.filter })
            knob->setDoubleClickReturnValue (true, 0.0);

        controls.fader.setSliderStyle (juce::Slider::LinearVertical);
        controls.fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        controls.fader.setRange (0.0, 1.0);
        controls.fader.setValue (channel.fader.load(), juce::dontSendNotification);
        controls.fader.setColour (juce::Slider::trackColourId, colour);
        controls.fader.setTooltip (fr ("Volume du deck ") + deck);
        controls.fader.onValueChange = [&controls, &channel] { channel.fader = (float) controls.fader.getValue(); };
        addAndMakeVisible (controls.fader);

        controls.cue.setButtonText ("CUE");
        controls.cue.setClickingTogglesState (true);
        controls.cue.setToggleState (channel.cue.load(), juce::dontSendNotification);
        controls.cue.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffa23a));
        controls.cue.setTooltip (fr ("Écouter le deck ") + deck + fr (" au casque, avant son volume"));
        controls.cue.onClick = [&controls, &channel] { channel.cue = controls.cue.getToggleState(); };
        addAndMakeVisible (controls.cue);
    }

    void MixerComponent::updateCurveButton()
    {
        const auto scratch = (CrossfaderCurve) parameters.crossfaderCurve.load() == CrossfaderCurve::scratch;
        curveButton.setButtonText (scratch ? "SCRATCH" : "MIX");
    }

    //==============================================================================
    void MixerComponent::resized()
    {
        labels.clear();

        auto r = getLocalBounds().reduced (theme::gap / 2).reduced (10, 8);
        titleArea = r.removeFromTop (22);

        auto bottom = r.removeFromBottom (30);
        curveButton.setBounds (bottom.removeFromRight (64).withSizeKeepingCentre (64, 22));
        bottom.removeFromRight (6);
        labels.push_back ({ bottom.removeFromLeft (14), "A" });
        labels.push_back ({ bottom.removeFromRight (14), "B" });
        crossfader.setBounds (bottom);

        r.removeFromBottom (4);

        const auto sideWidth = juce::jlimit (52, 84, r.getWidth() / 3);
        auto left = r.removeFromLeft (sideWidth);
        auto right = r.removeFromRight (sideWidth);
        auto centre = r.reduced (4, 0);

        // Volumes et CUE en bas des colonnes de côté, boutons rotatifs au-dessus.
        const auto faderHeight = juce::jlimit (56, 84, left.getHeight() / 4);

        auto layoutSide = [this, faderHeight] (juce::Rectangle<int> column, Channel& controls)
        {
            auto faderArea = column.removeFromBottom (faderHeight);
            controls.cue.setBounds (faderArea.removeFromBottom (22).reduced (6, 0));
            controls.fader.setBounds (faderArea.reduced (0, 4));

            const char* names[] = { "TRIM", "HI", "MID", "LOW", "FILTER" };
            juce::Slider* knobs[] = { &controls.trim, &controls.high, &controls.mid, &controls.low, &controls.filter };

            // Assez de hauteur : un bouton par rangée ; sinon deux par rangée (TRIM HI / MID LOW / FILTER).
            const bool single = column.getHeight() / 5 >= 40;
            const auto numRows = single ? 5 : 3;
            const auto rowHeight = column.getHeight() / numRows;
            for (int i = 0; i < 5; ++i)
            {
                juce::Rectangle<int> cell;
                if (single)
                    cell = column.withHeight (rowHeight).withY (column.getY() + i * rowHeight);
                else
                {
                    const auto row = i / 2;
                    const auto half = column.getWidth() / 2;
                    cell = { column.getX() + (i == 4 ? half / 2 : (i % 2) * half), column.getY() + row * rowHeight, half, rowHeight };
                }
                labels.push_back ({ cell.removeFromBottom (11), names[i] });
                const auto size = juce::jmin (cell.getWidth(), cell.getHeight());
                knobs[i]->setBounds (cell.withSizeKeepingCentre (size, size));
            }
        };

        layoutSide (left, channels[0]);
        layoutSide (right, channels[1]);

        // Centre : Master en haut, vu-mètres, puis réglages du casque en bas.
        auto masterRow = centre.removeFromTop (juce::jmin (54, centre.getHeight() / 5));
        labels.push_back ({ masterRow.removeFromBottom (11), "MASTER" });
        master.setBounds (masterRow.withSizeKeepingCentre (masterRow.getHeight(), masterRow.getHeight()));

        auto phonesRow = centre.removeFromBottom (juce::jmin (54, centre.getHeight() / 4));
        auto mixArea = phonesRow.removeFromLeft (phonesRow.getWidth() / 2);
        labels.push_back ({ mixArea.removeFromBottom (11), "CUE/MST" });
        labels.push_back ({ phonesRow.removeFromBottom (11), "CASQUE" });
        const auto phonesSize = juce::jmin (mixArea.getWidth(), mixArea.getHeight());
        cueMix.setBounds (mixArea.withSizeKeepingCentre (phonesSize, phonesSize));
        headphones.setBounds (phonesRow.withSizeKeepingCentre (phonesSize, phonesSize));

        centre.reduce (0, 6);
        const auto meterWidth = juce::jmin (10, centre.getWidth() / 6);
        const auto gap = (centre.getWidth() - 4 * meterWidth) / 5;
        auto meters = centre;
        meters.removeFromLeft (gap);
        meterAreas[0] = meters.removeFromLeft (meterWidth);
        meters.removeFromLeft (gap);
        meterAreas[1] = meters.removeFromLeft (meterWidth);
        meters.removeFromLeft (gap);
        masterMeterArea = meters.removeFromLeft (2 * meterWidth + gap);
    }

    void MixerComponent::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat().reduced ((float) theme::gap * 0.5f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (bounds, theme::cornerRadius);
        g.setColour (theme::neutral.withAlpha (0.6f));
        g.drawRoundedRectangle (bounds.reduced (0.75f), theme::cornerRadius, 1.5f);

        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText ("MIXER", titleArea, juce::Justification::centredLeft, false);

        const bool limiting = juce::Time::getMillisecondCounter() < limitingUntil;

        if (limiting)
        {
            g.setColour (theme::error);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (fr ("PROTECTION"), titleArea, juce::Justification::centredRight, false);
        }

        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));

        for (const auto& [area, text] : labels)
            g.drawText (text, area, juce::Justification::centred, false);

        paintMeter (g, meterAreas[0].toFloat(), channelLevels[0], false);
        paintMeter (g, meterAreas[1].toFloat(), channelLevels[1], false);

        auto masterArea = masterMeterArea.toFloat();
        const auto half = (masterArea.getWidth() - 2.0f) * 0.5f;
        paintMeter (g, masterArea.removeFromLeft (half), masterLevelLeft, limiting);
        paintMeter (g, masterArea.removeFromRight (half), masterLevelRight, limiting);
    }

    void MixerComponent::paintMeter (juce::Graphics& g, juce::Rectangle<float> area, float level, bool clipped) const
    {
        g.setColour (theme::background);
        g.fillRoundedRectangle (area, 2.0f);

        const auto height = area.getHeight() * meterProportion (level);

        if (height > 0.0f)
        {
            // Vert, puis jaune au-dessus de -12 dB, rouge au-dessus de -3 dB.
            const juce::ColourGradient gradient (juce::Colour (0xff3ddc84), area.getBottomLeft(),
                                                 juce::Colour (0xffff4d4d), area.getTopLeft(), false);
            auto coloured = gradient;
            coloured.addColour (1.0 - 12.0 / 48.0, juce::Colour (0xffffd23f));
            g.setGradientFill (coloured);
            g.fillRoundedRectangle (area.withTop (area.getBottom() - height), 2.0f);
        }

        if (clipped)
        {
            g.setColour (theme::error);
            g.fillRect (area.withHeight (3.0f));
        }
    }

    void MixerComponent::timerCallback()
    {
        const auto& meters = engine.getMixerMeters();

        // Les barres montent tout de suite et redescendent d'environ 20 dB par seconde.
        constexpr float fall = 0.73f;
        for (size_t i = 0; i < 2; ++i)
            channelLevels[i] = juce::jmax (meters.channelPeak[i].load(), channelLevels[i] * fall);

        masterLevelLeft = juce::jmax (meters.masterPeakLeft.load(), masterLevelLeft * fall);
        masterLevelRight = juce::jmax (meters.masterPeakRight.load(), masterLevelRight * fall);

        if (meters.limiting.load())
            limitingUntil = juce::Time::getMillisecondCounter() + 1000;

        // Les boutons suivent les changements venus d'ailleurs (contrôleur MIDI, plus tard).
        for (size_t i = 0; i < 2; ++i)
        {
            auto& controls = channels[i];
            const auto& channel = parameters.channels[i];
            follow (controls.trim, channel.trimDb.load());
            follow (controls.high, channel.high.load());
            follow (controls.mid, channel.mid.load());
            follow (controls.low, channel.low.load());
            follow (controls.filter, channel.filter.load());
            follow (controls.fader, channel.fader.load());
            controls.cue.setToggleState (channel.cue.load(), juce::dontSendNotification);
        }

        follow (master, parameters.master.load());
        follow (crossfader, parameters.crossfader.load());
        follow (cueMix, parameters.cueMix.load());
        follow (headphones, parameters.headphones.load());
        updateCurveButton();

        repaint();
    }
}
