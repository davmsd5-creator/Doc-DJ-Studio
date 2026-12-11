// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"

namespace docdj
{
    /** Dessine une waveform 3 bandes (graves, médiums, aigus), de startSeconds à endSeconds. */
    void drawWaveform (juce::Graphics& g, juce::Rectangle<int> area, const LoadedTrack& track,
                       double startSeconds, double endSeconds, juce::Colour accent);

    /** La waveform qui défile, centrée sur la tête de lecture, avec la grille des temps,
        le point CUE, les hot cues et la boucle. Glisser dessus = scratch ; molette = zoom. */
    class ScrollingWaveform final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        ScrollingWaveform (AudioEngine& engine, int deckIndex, juce::Colour accentColour);

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        void timerCallback() override;

        AudioEngine& engine;
        const int deck;
        const juce::Colour accent;
        std::shared_ptr<const LoadedTrack> track;
        DeckPlaybackState state;
        double secondsVisible = 10.0;
        float lastDragX = 0.0f;

        JUCE_DECLARE_NON_COPYABLE (ScrollingWaveform)
    };

    /** Le morceau en entier : partie jouée, marqueurs ; clic ou glisser = aller à cet endroit. */
    class TrackOverview final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        TrackOverview (AudioEngine& engine, int deckIndex, juce::Colour accentColour);

        /** Appelé par le deck à chaque rafraîchissement. */
        void update (const std::shared_ptr<const LoadedTrack>& newTrack, const DeckPlaybackState& newState);

        void paint (juce::Graphics&) override;
        void resized() override { cached = {}; }
        void mouseDown (const juce::MouseEvent& e) override { seekTo (e.x); }
        void mouseDrag (const juce::MouseEvent& e) override { seekTo (e.x); }

    private:
        void seekTo (int x);

        AudioEngine& engine;
        const int deck;
        const juce::Colour accent;
        std::shared_ptr<const LoadedTrack> track;
        DeckPlaybackState state;
        juce::Image cached;

        JUCE_DECLARE_NON_COPYABLE (TrackOverview)
    };
}
