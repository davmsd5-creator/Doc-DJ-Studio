// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/BpmPanel.h"

#include "Core/Text.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    BpmPanel::BpmPanel (AudioEngine& audioEngine)
        : engine (audioEngine), clock (audioEngine.getClockParameters())
    {
        const char* names[] = { "INTERNE", "DECK A", "DECK B", "EXTERNE" };
        const char* tips[] = { "Horloge interne au BPM saisi", "Le Deck A donne le tempo et la phase",
                               "Le Deck B donne le tempo et la phase", "BPM du DJ précédent, saisi ou tapé (TAP)" };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = sourceButtons[(size_t) i];
            b.setButtonText (names[i]);
            b.setTooltip (fr (tips[i]));
            ui::styleButton (b, i == 1 ? theme::deckA : i == 2 ? theme::deckB : theme::accent);
            b.onClick = [this, i] { clock.source = i; };
            addAndMakeVisible (b);
        }

        bpmEditor.setEditable (false, true, false);
        bpmEditor.setJustificationType (juce::Justification::centred);
        bpmEditor.setFont (juce::FontOptions (30.0f, juce::Font::bold));
        bpmEditor.setColour (juce::Label::textColourId, theme::textPrimary);
        bpmEditor.setTooltip (fr ("Double-clic pour saisir le BPM (0,01 près)"));
        bpmEditor.onTextChange = [this]
        {
            setManualBpm (bpmEditor.getText().replaceCharacter (',', '.').getDoubleValue());
        };
        addAndMakeVisible (bpmEditor);

        auto setUp = [this] (juce::TextButton& b, const juce::String& text, const juce::String& tip, std::function<void()> click)
        {
            b.setButtonText (text);
            b.setTooltip (tip);
            ui::styleButton (b, theme::accent);
            b.onClick = std::move (click);
            addAndMakeVisible (b);
        };
        setUp (minusOne, "-1", fr ("BPM − 1"), [this] { setManualBpm (getManualBpm() - 1.0); });
        setUp (minusFine, "-.01", fr ("BPM − 0,01"), [this] { setManualBpm (getManualBpm() - 0.01); });
        setUp (plusFine, "+.01", fr ("BPM + 0,01"), [this] { setManualBpm (getManualBpm() + 0.01); });
        setUp (plusOne, "+1", fr ("BPM + 1"), [this] { setManualBpm (getManualBpm() + 1.0); });
        setUp (halve, juce::String::fromUTF8 ("×½"), fr ("Demi-tempo"), [this] { setManualBpm (getManualBpm() * 0.5); });
        setUp (twice, juce::String::fromUTF8 ("×2"), fr ("Double tempo"), [this] { setManualBpm (getManualBpm() * 2.0); });
        setUp (tapButton, "TAP", fr ("Tapez sur les temps du DJ précédent : donne le BPM externe et cale la phase"), [this] { tap(); });
        setUp (phaseBack, juce::String::fromUTF8 ("◀ PHASE"), fr ("Recule la phase de l'horloge (2 % de temps)"),
               [this] { engine.clockCommand (AudioCommand::Type::clockShiftPhase, -0.02); });
        setUp (phaseForward, juce::String::fromUTF8 ("PHASE ▶"), fr ("Avance la phase de l'horloge (2 % de temps)"),
               [this] { engine.clockCommand (AudioCommand::Type::clockShiftPhase, 0.02); });

        startTimerHz (30);
    }

    ClockSource BpmPanel::getSource() const
    {
        return (ClockSource) juce::jlimit (0, 3, clock.source.load());
    }

    double BpmPanel::getManualBpm() const
    {
        return getSource() == ClockSource::internal ? clock.internalBpm.load() : clock.externalBpm.load();
    }

    void BpmPanel::setManualBpm (double value)
    {
        const auto cleaned = bpm::clean (value);
        if (cleaned <= 0.0)
            return;
        if (getSource() == ClockSource::internal)
            clock.internalBpm = cleaned;
        else
        {
            clock.externalBpm = cleaned;
            if (getSource() != ClockSource::external)
                clock.source = (int) ClockSource::external;
        }
    }

    void BpmPanel::tap()
    {
        const auto bpmValue = tapTempo.tap (juce::Time::getMillisecondCounterHiRes() / 1000.0);
        if (bpmValue > 0.0)
        {
            clock.externalBpm = bpmValue;
            clock.source = (int) ClockSource::external;
        }
        if (getSource() == ClockSource::external)
            engine.clockCommand (AudioCommand::Type::clockAlignBeat);   // un temps tombe maintenant
    }

    void BpmPanel::timerCallback()
    {
        const auto source = getSource();
        for (int i = 0; i < 4; ++i)
            sourceButtons[(size_t) i].setToggleState ((int) source == i, juce::dontSendNotification);

        const auto& feedback = engine.getClockFeedback();
        const bool manual = source == ClockSource::internal || source == ClockSource::external;
        const auto shown = manual ? getManualBpm() : (feedback.valid.load() ? feedback.bpm.load() : 0.0);
        if (! bpmEditor.isBeingEdited())
            bpmEditor.setText (ui::formatBpm (shown), juce::dontSendNotification);
        bpmEditor.setEditable (false, manual, false);

        for (auto* b : { &minusOne, &minusFine, &plusFine, &plusOne, &halve, &twice, &phaseBack, &phaseForward })
            b->setEnabled (manual);

        shownBeats = feedback.valid.load() ? feedback.beats.load() : -1.0;
        repaint (flashArea);
    }

    void BpmPanel::paint (juce::Graphics& g)
    {
        ui::paintPanel (g, getLocalBounds(), theme::accent, fr ("BPM MANUEL · MASTER CLOCK"));

        // Flash des temps : 4 cases, le temps en cours allumé.
        if (! flashArea.isEmpty())
        {
            const auto beatInBar = shownBeats >= 0.0 ? (int) std::fmod (std::floor (shownBeats), 4.0) : -1;
            const auto fraction = shownBeats >= 0.0 ? shownBeats - std::floor (shownBeats) : 1.0;
            auto area = flashArea;
            const auto w = area.getWidth() / 4;
            for (int i = 0; i < 4; ++i)
            {
                auto cell = area.removeFromLeft (w).reduced (2, 0).toFloat();
                const bool on = i == beatInBar;
                g.setColour (on ? (i == 0 ? theme::error : theme::accent).withAlpha ((float) (1.0 - 0.6 * fraction)) : theme::panelRaised);
                g.fillRoundedRectangle (cell, 3.0f);
            }
        }

        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (11.0f));
        g.drawFittedText (fr ("Le BPM saisi donne le tempo, pas la phase : calez-la à l'oreille avec TAP et PHASE."),
                          infoArea, juce::Justification::topLeft, 3);
    }

    void BpmPanel::resized()
    {
        auto area = ui::panelContent (getLocalBounds(), true);
        const auto row = juce::jlimit (18, 26, area.getHeight() / 9);

        auto sources = area.removeFromTop (row);
        const auto w = sources.getWidth() / 4;
        for (auto& b : sourceButtons)
            b.setBounds (sources.removeFromLeft (w).reduced (1, 0));

        area.removeFromTop (4);
        auto bpmRow = area.removeFromTop (juce::jlimit (28, 44, area.getHeight() / 4));
        tapButton.setBounds (bpmRow.removeFromRight (64).reduced (1, 2));
        bpmEditor.setBounds (bpmRow);

        area.removeFromTop (4);
        auto fine = area.removeFromTop (row);
        const auto fw = fine.getWidth() / 6;
        for (auto* b : { &minusOne, &minusFine, &plusFine, &plusOne, &halve, &twice })
            b->setBounds (fine.removeFromLeft (fw).reduced (1, 0));

        area.removeFromTop (4);
        auto phase = area.removeFromTop (row);
        phaseBack.setBounds (phase.removeFromLeft (phase.getWidth() / 4).reduced (1, 0));
        phaseForward.setBounds (phase.removeFromRight (phase.getWidth() / 3).reduced (1, 0));
        flashArea = phase.reduced (4, 3);

        area.removeFromTop (4);
        infoArea = area;
    }
}
