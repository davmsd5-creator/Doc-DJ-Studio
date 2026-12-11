// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/JogWheel.h"

#include "Core/Text.h"
#include "DeckEngine/DeckPlayer.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    JogWheel::JogWheel (AudioEngine& audioEngine, int deckIndex, juce::Colour accentColour)
        : engine (audioEngine), deck (deckIndex), accent (accentColour)
    {
        setTooltip (fr ("Jog : cliquez et tournez pour scratcher • molette : nudge (rattraper la phase)"));
    }

    void JogWheel::update (const DeckPlaybackState& newState)
    {
        state = newState;
        repaint();
    }

    void JogWheel::paint (juce::Graphics& g)
    {
        const auto size = (float) juce::jmin (getWidth(), getHeight()) - 4.0f;
        const auto area = getLocalBounds().toFloat().withSizeKeepingCentre (size, size);
        const auto c = area.getCentre();
        const auto radius = size * 0.5f;
        const auto ringWidth = juce::jmax (4.0f, size * 0.07f);
        constexpr auto twoPi = juce::MathConstants<float>::twoPi;

        // Plateau
        g.setColour (theme::panelRaised);
        g.fillEllipse (area.reduced (ringWidth));
        g.setColour (theme::border);
        g.drawEllipse (area.reduced (ringWidth), 1.0f);

        // Anneau de progression (rouge et clignotant dans les 30 dernières secondes)
        const auto ringRadius = radius - ringWidth * 0.5f;
        juce::Path track;
        track.addCentredArc (c.x, c.y, ringRadius, ringRadius, 0.0f, 0.0f, twoPi, true);
        g.setColour (theme::background);
        g.strokePath (track, juce::PathStrokeType (ringWidth));

        if (state.hasTrack && state.length > 0.0)
        {
            const auto played = (float) juce::jlimit (0.0, 1.0, state.position / state.length);
            const auto remaining = state.length - state.position;
            auto colour = accent;
            if (remaining < 30.0)
            {
                const bool flash = (juce::Time::getMillisecondCounter() / 400) % 2 == 0;
                colour = theme::error.withAlpha (flash || ! state.playing ? 1.0f : 0.35f);
            }
            juce::Path progress;
            progress.addCentredArc (c.x, c.y, ringRadius, ringRadius, 0.0f, 0.0f, twoPi * played, true);
            g.setColour (colour);
            g.strokePath (progress, juce::PathStrokeType (ringWidth));

            // Hot cues et point CUE sur l'anneau
            auto dot = [&] (double seconds, juce::Colour col, float scale)
            {
                const auto a = twoPi * (float) (seconds / state.length);
                const auto p = c.getPointOnCircumference (ringRadius, a);
                const auto d = ringWidth * scale;
                g.setColour (col);
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (p));
            };
            for (size_t i = 0; i < state.hotCues.size(); ++i)
                if (state.hotCues[i] >= 0.0)
                    dot (state.hotCues[i], ui::hotCueColours[i], 1.0f);
            dot (state.cuePoint, ui::cueColour, 0.7f);

            // Repère qui tourne à 33⅓ tours/min
            const auto angle = twoPi * (float) std::fmod (state.position / DeckPlayer::secondsPerTurn, 1.0);
            const auto inner = radius - ringWidth;
            juce::Line<float> marker (c.getPointOnCircumference (inner * 0.55f, angle), c.getPointOnCircumference (inner - 3.0f, angle));
            g.setColour (state.scratching ? juce::Colours::white : accent.brighter (0.3f));
            g.drawLine (marker, juce::jmax (2.0f, size * 0.025f));
        }

        // Centre : BPM et pitch
        const auto centre = area.withSizeKeepingCentre (size * 0.55f, size * 0.36f);
        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (juce::jmax (12.0f, size * 0.12f), juce::Font::bold));
        g.drawText (ui::formatBpm (state.bpm), centre.withTrimmedBottom (centre.getHeight() * 0.45f),
                    juce::Justification::centredBottom, false);
        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (juce::jmax (10.0f, size * 0.075f)));
        const auto pitch = state.pitchPercent;
        g.drawText ((pitch >= 0.0 ? "+" : "") + juce::String (pitch, 2) + " %" + (state.keyLock ? "  KEY" : ""),
                    centre.withTrimmedTop (centre.getHeight() * 0.58f), juce::Justification::centredTop, false);
    }

    float JogWheel::angleAt (juce::Point<float> p) const
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        return std::atan2 (p.x - c.x, c.y - p.y);
    }

    void JogWheel::mouseDown (const juce::MouseEvent& e)
    {
        if (! state.hasTrack)
            return;
        touching = true;
        lastAngle = angleAt (e.position);
        engine.getDeckControls (deck).jogTouched = true;
        repaint();
    }

    void JogWheel::mouseDrag (const juce::MouseEvent& e)
    {
        if (! touching)
            return;
        const auto a = angleAt (e.position);
        auto delta = a - lastAngle;
        if (delta > juce::MathConstants<float>::pi)
            delta -= juce::MathConstants<float>::twoPi;
        else if (delta < -juce::MathConstants<float>::pi)
            delta += juce::MathConstants<float>::twoPi;
        lastAngle = a;
        engine.getDeckControls (deck).addJogTurns (delta / juce::MathConstants<double>::twoPi);
    }

    void JogWheel::mouseUp (const juce::MouseEvent&)
    {
        touching = false;
        engine.getDeckControls (deck).jogTouched = false;
    }

    void JogWheel::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        if (state.hasTrack)
            engine.getDeckControls (deck).addJogTurns ((wheel.deltaY + wheel.deltaX) * 0.25);
    }
}
