// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/WaveformView.h"

#include "Core/Text.h"
#include "DeckEngine/DeckPlayer.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    void drawWaveform (juce::Graphics& g, juce::Rectangle<int> area, const LoadedTrack& track,
                       double startSeconds, double endSeconds, juce::Colour accent)
    {
        const auto& wave = track.waveform;
        const auto width = area.getWidth();
        if (wave.getNumBins() == 0 || width <= 0 || track.info.sampleRate <= 0.0)
            return;

        const auto binsPerSecond = track.info.sampleRate / WaveformData::samplesPerBin;
        const auto secondsPerPixel = (endSeconds - startSeconds) / width;
        const auto duration = track.info.getDurationSeconds();
        const auto mid = (float) area.getCentreY();
        const auto half = area.getHeight() * 0.5f;

        // Une forme par bande (graves, médiums, aigus) : 3 dessins seulement, quelle que soit la largeur.
        juce::Path bands[3];
        const float scale[3] = { 1.0f, 0.8f, 0.55f };
        std::vector<float> peaks ((size_t) width * 3, 0.0f);

        for (int x = 0; x < width; ++x)
        {
            const auto t0 = startSeconds + x * secondsPerPixel;
            if (t0 < 0.0 || t0 > duration)
                continue;
            float lo, md, hi;
            wave.getPeaks (t0 * binsPerSecond, (t0 + secondsPerPixel) * binsPerSecond, lo, md, hi);
            peaks[(size_t) x * 3] = lo;
            peaks[(size_t) x * 3 + 1] = md;
            peaks[(size_t) x * 3 + 2] = hi;
        }

        for (int b = 0; b < 3; ++b)
        {
            auto& path = bands[b];
            const auto left = (float) area.getX();
            path.startNewSubPath (left, mid);
            for (int x = 0; x < width; ++x)
                path.lineTo (left + (float) x, mid - peaks[(size_t) x * 3 + (size_t) b] * scale[b] * half);
            for (int x = width - 1; x >= 0; --x)
                path.lineTo (left + (float) x, mid + peaks[(size_t) x * 3 + (size_t) b] * scale[b] * half);
            path.closeSubPath();
        }

        g.setColour (accent);
        g.fillPath (bands[0]);
        g.setColour (accent.interpolatedWith (juce::Colours::white, 0.45f));
        g.fillPath (bands[1]);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.fillPath (bands[2]);
    }

    // ------------------------------------------------------------------ waveform qui défile

    ScrollingWaveform::ScrollingWaveform (AudioEngine& audioEngine, int deckIndex, juce::Colour accentColour)
        : engine (audioEngine), deck (deckIndex), accent (accentColour)
    {
        setOpaque (true);
        setTooltip (fr ("Glisser : scratch • Molette : zoom"));
        startTimerHz (60);
    }

    void ScrollingWaveform::timerCallback()
    {
        track = engine.getDeckTrack (deck);
        const auto previous = state.position;
        state = engine.getDeckState (deck);
        if (state.playing || std::abs (previous - state.position) > 1.0e-4 || track == nullptr)
            repaint();
    }

    void ScrollingWaveform::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);
        const auto bounds = getLocalBounds();
        if (track == nullptr || ! state.hasTrack || bounds.isEmpty())
        {
            g.setColour (theme::textSecondary.withAlpha (0.6f));
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (fr ("DECK ") + juce::String::charToString ((juce::juce_wchar) ('A' + deck)) + fr (" : aucun morceau"),
                        bounds.reduced (8, 2), juce::Justification::centredLeft, true);
            return;
        }

        const auto start = state.position - secondsVisible * 0.5;
        const auto end = state.position + secondsVisible * 0.5;
        drawWaveform (g, bounds.reduced (0, 2), *track, start, end, accent);

        const auto toX = [&] (double seconds) { return (float) ((seconds - start) / (end - start) * bounds.getWidth()); };
        const auto h = (float) bounds.getHeight();
        g.setColour (theme::background.withAlpha (0.5f));   // partie déjà jouée, plus sombre
        g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, bounds.getWidth() * 0.5f, h));

        // Boucle
        if (state.loopStart >= 0.0 && state.loopEnd > state.loopStart)
        {
            const auto x1 = toX (state.loopStart), x2 = toX (state.loopEnd);
            g.setColour (ui::loopColour.withAlpha (state.looping ? 0.22f : 0.08f));
            g.fillRect (juce::Rectangle<float> (x1, 0.0f, x2 - x1, h));
        }

        // Grille des temps (mesures de 4 temps plus visibles)
        if (state.nativeBpm > 0.0)
        {
            const auto beatSeconds = 60.0 / state.nativeBpm;
            auto beat = std::ceil ((start - state.firstBeat) / beatSeconds);
            for (auto t = state.firstBeat + beat * beatSeconds; t < end; t += beatSeconds, beat += 1.0)
            {
                const bool bar = ((long long) beat % 4) == 0;
                g.setColour (juce::Colours::white.withAlpha (bar ? 0.55f : 0.18f));
                g.fillRect (juce::Rectangle<float> (toX (t) - 0.5f, 0.0f, bar ? 1.5f : 1.0f, bar ? h : h * 0.18f));
            }
        }

        // Point CUE et hot cues
        g.setColour (ui::cueColour);
        g.fillRect (juce::Rectangle<float> (toX (state.cuePoint) - 1.0f, 0.0f, 2.0f, h));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        for (size_t i = 0; i < state.hotCues.size(); ++i)
            if (state.hotCues[i] >= 0.0)
            {
                const auto x = toX (state.hotCues[i]);
                g.setColour (ui::hotCueColours[i]);
                g.fillRect (juce::Rectangle<float> (x - 1.0f, 0.0f, 2.0f, h));
                g.fillRect (juce::Rectangle<float> (x, 0.0f, 13.0f, 13.0f));
                g.setColour (juce::Colours::black);
                g.drawText (juce::String ((int) i + 1), juce::Rectangle<float> (x, 0.0f, 13.0f, 13.0f), juce::Justification::centred);
            }

        // Tête de lecture
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> (bounds.getWidth() * 0.5f - 1.0f, 0.0f, 2.0f, h));

        g.setColour (accent);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + deck)), bounds.reduced (6, 2),
                    juce::Justification::topLeft, false);
    }

    void ScrollingWaveform::mouseDown (const juce::MouseEvent& e)
    {
        if (! state.hasTrack)
            return;
        lastDragX = e.position.x;
        engine.getDeckControls (deck).jogTouched = true;
    }

    void ScrollingWaveform::mouseDrag (const juce::MouseEvent& e)
    {
        if (! state.hasTrack || getWidth() <= 0)
            return;
        const auto dx = e.position.x - lastDragX;
        lastDragX = e.position.x;
        const auto seconds = -dx * secondsVisible / getWidth();
        engine.getDeckControls (deck).addJogTurns (seconds / DeckPlayer::secondsPerTurn);
    }

    void ScrollingWaveform::mouseUp (const juce::MouseEvent&)
    {
        engine.getDeckControls (deck).jogTouched = false;
    }

    void ScrollingWaveform::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        secondsVisible = juce::jlimit (2.0, 40.0, secondsVisible * (wheel.deltaY > 0 ? 0.85 : 1.0 / 0.85));
        repaint();
    }

    // ------------------------------------------------------------------ vue d'ensemble

    TrackOverview::TrackOverview (AudioEngine& audioEngine, int deckIndex, juce::Colour accentColour)
        : engine (audioEngine), deck (deckIndex), accent (accentColour)
    {
        setTooltip (fr ("Cliquez pour aller à cet endroit du morceau"));
    }

    void TrackOverview::update (const std::shared_ptr<const LoadedTrack>& newTrack, const DeckPlaybackState& newState)
    {
        if (newTrack != track)
        {
            track = newTrack;
            cached = {};
        }
        state = newState;
        repaint();
    }

    void TrackOverview::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds();
        g.setColour (theme::background);
        g.fillRoundedRectangle (bounds.toFloat(), 4.0f);
        if (track == nullptr || ! state.hasTrack || state.length <= 0.0 || bounds.isEmpty())
            return;

        if (cached.isNull())
        {
            cached = juce::Image (juce::Image::ARGB, bounds.getWidth(), bounds.getHeight(), true);
            juce::Graphics imageGraphics (cached);
            drawWaveform (imageGraphics, cached.getBounds(), *track, 0.0, state.length, accent);
        }
        g.drawImageAt (cached, 0, 0);

        const auto w = (float) bounds.getWidth(), h = (float) bounds.getHeight();
        const auto toX = [&] (double seconds) { return (float) (seconds / state.length) * w; };

        g.setColour (juce::Colours::black.withAlpha (0.45f));   // partie déjà jouée
        g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, toX (state.position), h));

        if (state.loopStart >= 0.0 && state.loopEnd > state.loopStart)
        {
            g.setColour (ui::loopColour.withAlpha (0.35f));
            g.fillRect (juce::Rectangle<float> (toX (state.loopStart), 0.0f, juce::jmax (2.0f, toX (state.loopEnd) - toX (state.loopStart)), h));
        }

        for (size_t i = 0; i < state.hotCues.size(); ++i)
            if (state.hotCues[i] >= 0.0)
            {
                g.setColour (ui::hotCueColours[i]);
                g.fillRect (juce::Rectangle<float> (toX (state.hotCues[i]) - 1.0f, 0.0f, 2.0f, h * 0.45f));
            }

        g.setColour (ui::cueColour);
        g.fillRect (juce::Rectangle<float> (toX (state.cuePoint) - 1.0f, h * 0.55f, 2.0f, h * 0.45f));
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> (toX (state.position) - 1.0f, 0.0f, 2.0f, h));
    }

    void TrackOverview::seekTo (int x)
    {
        if (state.hasTrack && state.length > 0.0 && getWidth() > 0)
            engine.deckSeek (deck, juce::jlimit (0.0, 1.0, (double) x / getWidth()) * state.length);
    }
}
