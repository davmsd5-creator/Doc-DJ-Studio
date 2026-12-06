// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/DeckComponent.h"
#include "UserInterface/Theme.h"
#include "Core/Text.h"

#include <cmath>

namespace docdj
{
    namespace
    {
        constexpr int headerHeight = 30;
        constexpr int footerHeight = 18;
        constexpr int transportHeight = 46;

        const juce::Colour cueMarkerColour { 0xffffa23a };

        juce::Rectangle<int> contentArea (juce::Rectangle<int> bounds)
        {
            return bounds.reduced (theme::gap / 2).reduced (14, 8);
        }

        /** « 1:23.4 » : minutes, secondes et dixièmes, comme sur les platines. */
        juce::String formatClock (double seconds)
        {
            const auto tenths = (juce::int64) std::floor (juce::jmax (0.0, seconds) * 10.0);
            const auto minutes = tenths / 600;
            const auto secs = (tenths / 10) % 60;
            return juce::String (minutes) + ":" + juce::String (secs).paddedLeft ('0', 2) + "." + juce::String (tenths % 10);
        }
    }

    DeckComponent::DeckComponent (Deck& deckToShow, DeckManager& deckManager, AudioEngine& audioEngine, juce::Colour accentColour)
        : deck (deckToShow),
          manager (deckManager),
          engine (audioEngine),
          accent (accentColour),
          supportedFormats (describeSupportedFormats (deckManager.getFormats())),
          cueButton (TransportButton::Kind::cue, accentColour),
          playButton (TransportButton::Kind::playPause, accentColour)
    {
        setTitle (deck.getName());

        loadButton.setButtonText (fr ("Charger…"));
        loadButton.setTooltip (fr ("Choisir un morceau. Vous pouvez aussi le glisser ici depuis un dossier."));
        loadButton.onClick = [this] { chooseFile(); };
        addAndMakeVisible (loadButton);

        ejectButton.setButtonText (fr ("Éjecter"));
        ejectButton.setTooltip (fr ("Retirer le morceau du deck"));
        ejectButton.onClick = [this]
        {
            if (! refuseIfPlaying())
                deck.eject();
        };
        addAndMakeVisible (ejectButton);

        cueButton.setTooltip (fr ("CUE : en lecture, revient au point CUE ; à l'arrêt, pose le point CUE "
                                  "et fait écouter tant qu'on appuie"));
        cueButton.onPressChanged = [this] (bool pressed) { engine.deckCue (deck.getIndex(), pressed); };
        addAndMakeVisible (cueButton);

        playButton.setTooltip (fr ("Lecture / pause"));
        playButton.onPressChanged = [this] (bool pressed)
        {
            if (pressed)
                engine.deckPlayPause (deck.getIndex());
        };
        addAndMakeVisible (playButton);

        deck.addListener (this);
        updateControls();

        // Position, temps et état des boutons suivent le thread audio (30 fois par seconde).
        startTimerHz (30);
    }

    DeckComponent::~DeckComponent()
    {
        deck.removeListener (this);
    }

    //==============================================================================
    void DeckComponent::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat().reduced ((float) theme::gap * 0.5f);

        g.setColour (isDragOver ? theme::panelRaised : theme::panel);
        g.fillRoundedRectangle (bounds, theme::cornerRadius);

        g.setColour (accent.withAlpha (isDragOver ? 1.0f : 0.6f));
        g.drawRoundedRectangle (bounds.reduced (0.75f), theme::cornerRadius, isDragOver ? 2.5f : 1.5f);

        auto area = contentArea (getLocalBounds());

        auto header = area.removeFromTop (headerHeight);
        header.setRight (ejectButton.getX() - 8);
        g.setColour (accent);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (deck.getName(), header, juce::Justification::centredLeft, true);

        // Message bref (ex. : chargement refusé), sinon rappel honnête de ce qui manque encore.
        const auto footer = area.removeFromBottom (footerHeight);
        const bool showNotice = notice.isNotEmpty() && juce::Time::getMillisecondCounter() < noticeUntil;
        g.setColour (showNotice ? theme::error : theme::textSecondary.withAlpha (0.7f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (showNotice ? notice : fr ("Pitch, sync et jog : étapes 8 à 11"), footer,
                    juce::Justification::centredLeft, true);

        area.removeFromTop (6);

        switch (deck.getState())
        {
            case Deck::State::empty:   paintEmpty (g, area);   break;
            case Deck::State::loading: paintLoading (g, area); break;
            case Deck::State::loaded:  paintLoaded (g, area);  break;
            case Deck::State::failed:  paintFailed (g, area);  break;
        }

        if (deck.getState() == Deck::State::loaded)
            paintPlayback (g);
    }

    void DeckComponent::paintEmpty (juce::Graphics& g, juce::Rectangle<int> area) const
    {
        const auto dropZone = area.reduced (0, 4).toFloat();

        juce::Path outline;
        outline.addRoundedRectangle (dropZone, theme::cornerRadius);

        juce::Path dashed;
        const float dashes[] = { 6.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour ((isDragOver ? accent : theme::border).withAlpha (isDragOver ? 0.9f : 1.0f));
        g.fillPath (dashed);

        auto text = dropZone.toNearestInt().withSizeKeepingCentre (dropZone.toNearestInt().getWidth() - 20, 66);

        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText (fr ("Glissez un morceau ici"), text.removeFromTop (24), juce::Justification::centred, true);

        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (fr ("ou cliquez sur « Charger… »"), text.removeFromTop (20), juce::Justification::centred, true);

        g.setColour (theme::textSecondary.withAlpha (0.75f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (supportedFormats, text, juce::Justification::centred, true);
    }

    void DeckComponent::paintLoading (juce::Graphics& g, juce::Rectangle<int> area) const
    {
        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawText (deck.getFile().getFileNameWithoutExtension(), area.removeFromTop (26),
                    juce::Justification::centredLeft, true);

        const auto progress = juce::jlimit (0.0f, 1.0f, deck.getLoadingProgress());

        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (fr ("Chargement en mémoire… ") + juce::String (juce::roundToInt (progress * 100.0f)) + " %",
                    area.removeFromTop (22), juce::Justification::centredLeft, true);

        const auto bar = area.removeFromTop (14).withSizeKeepingCentre (area.getWidth(), 6).toFloat();
        g.setColour (theme::border);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (accent);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (6.0f, bar.getWidth() * progress)), 3.0f);
    }

    void DeckComponent::paintLoaded (juce::Graphics& g, juce::Rectangle<int> area) const
    {
        const auto track = deck.getTrack();

        if (track == nullptr)
            return;

        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.drawText (track->info.title, area.removeFromTop (28), juce::Justification::centredLeft, true);

        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (describeTrack (track->info), area.removeFromTop (22), juce::Justification::centredLeft, true);

        g.setColour (theme::textSecondary.withAlpha (0.75f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (fr ("Dossier : ") + track->info.file.getParentDirectory().getFullPathName(),
                    area.removeFromTop (20), juce::Justification::centredLeft, true);
    }

    void DeckComponent::paintFailed (juce::Graphics& g, juce::Rectangle<int> area) const
    {
        g.setColour (theme::error);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (fr ("Chargement impossible"), area.removeFromTop (24), juce::Justification::centredLeft, true);

        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (deck.getErrorMessage(), area.removeFromTop (54), juce::Justification::topLeft, 3, 1.0f);
    }

    void DeckComponent::paintPlayback (juce::Graphics& g) const
    {
        // Temps écoulé (à gauche) et restant (à droite), en grand.
        auto times = timeArea;
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.setColour (theme::textPrimary);
        g.drawText (formatClock (playback.position), times.removeFromLeft (times.getWidth() / 2),
                    juce::Justification::centredLeft, false);

        const auto remaining = playback.length - playback.position;
        g.setColour (remaining < 30.0 && playback.playing ? theme::error : theme::textSecondary);
        g.drawText ("-" + formatClock (remaining), times, juce::Justification::centredRight, false);

        // Barre de position : cliquer ou glisser pour se déplacer.
        const auto bar = progressArea.toFloat();
        g.setColour (theme::border);
        g.fillRoundedRectangle (bar, 4.0f);

        if (playback.length > 0.0)
        {
            const auto played = (float) juce::jlimit (0.0, 1.0, playback.position / playback.length);
            g.setColour (accent.withAlpha (0.85f));
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (4.0f, bar.getWidth() * played)), 4.0f);

            const auto cueX = bar.getX() + bar.getWidth() * (float) juce::jlimit (0.0, 1.0, playback.cuePoint / playback.length);
            juce::Path marker;
            marker.addTriangle (cueX - 5.0f, bar.getY() - 7.0f, cueX + 5.0f, bar.getY() - 7.0f, cueX, bar.getY() - 1.0f);
            g.setColour (cueMarkerColour);
            g.fillPath (marker);
            g.fillRect (juce::Rectangle<float> (cueX - 0.75f, bar.getY(), 1.5f, bar.getHeight()));
        }
    }

    void DeckComponent::resized()
    {
        auto area = contentArea (getLocalBounds());
        auto header = area.removeFromTop (headerHeight);

        loadButton.setBounds (header.removeFromRight (100).withSizeKeepingCentre (100, 26));
        header.removeFromRight (8);
        ejectButton.setBounds (header.removeFromRight (84).withSizeKeepingCentre (84, 26));

        // En bas du deck : temps, barre de position, puis boutons CUE et PLAY.
        area.removeFromBottom (footerHeight + 4);
        auto transport = area.removeFromBottom (transportHeight);
        cueButton.setBounds (transport.removeFromLeft (88));
        transport.removeFromLeft (10);
        playButton.setBounds (transport.removeFromLeft (88));

        area.removeFromBottom (10);
        progressArea = area.removeFromBottom (10);
        area.removeFromBottom (10);
        timeArea = area.removeFromBottom (34);
    }

    //==============================================================================
    void DeckComponent::mouseDown (const juce::MouseEvent& event)
    {
        if (deck.getState() == Deck::State::loaded && progressArea.expanded (0, 8).contains (event.getPosition()))
            seekToX (event.x);
    }

    void DeckComponent::mouseDrag (const juce::MouseEvent& event)
    {
        if (deck.getState() == Deck::State::loaded && progressArea.expanded (0, 8).contains (event.getMouseDownPosition()))
            seekToX (event.x);
    }

    void DeckComponent::seekToX (int x)
    {
        if (playback.length <= 0.0 || progressArea.getWidth() <= 0)
            return;

        const auto proportion = juce::jlimit (0.0, 1.0, (double) (x - progressArea.getX()) / progressArea.getWidth());
        engine.deckSeek (deck.getIndex(), proportion * playback.length);
    }

    //==============================================================================
    bool DeckComponent::isInterestedInFileDrag (const juce::StringArray& files)
    {
        for (const auto& path : files)
            if (juce::File::isAbsolutePath (path) && canLoadFile (manager.getFormats(), juce::File (path)))
                return true;

        return false;
    }

    void DeckComponent::fileDragEnter (const juce::StringArray&, int, int)
    {
        isDragOver = true;
        repaint();
    }

    void DeckComponent::fileDragExit (const juce::StringArray&)
    {
        isDragOver = false;
        repaint();
    }

    void DeckComponent::filesDropped (const juce::StringArray& files, int, int)
    {
        isDragOver = false;
        repaint();

        // Un seul morceau par deck : le premier fichier lisible.
        for (const auto& path : files)
        {
            if (juce::File::isAbsolutePath (path))
            {
                const juce::File file (path);

                if (canLoadFile (manager.getFormats(), file))
                {
                    loadFile (file);
                    return;
                }
            }
        }
    }

    //==============================================================================
    void DeckComponent::chooseFile()
    {
        if (refuseIfPlaying())
            return;

        auto folder = manager.getLastBrowseFolder();

        if (! folder.isDirectory())
            folder = juce::File::getSpecialLocation (juce::File::userMusicDirectory);

        chooser = std::make_unique<juce::FileChooser> (fr ("Charger un morceau sur le ") + deck.getName(),
                                                       folder,
                                                       manager.getFormats().getWildcardForAllFormats());

        // Le choix arrive plus tard ; si le deck disparaît avant, le sélecteur est fermé avec lui.
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fileChooser)
                              {
                                  const auto result = fileChooser.getResult();

                                  if (result.existsAsFile())
                                      loadFile (result);
                              });
    }

    void DeckComponent::loadFile (const juce::File& file)
    {
        if (refuseIfPlaying())
            return;

        manager.setLastBrowseFolder (file.getParentDirectory());
        deck.load (file);
    }

    bool DeckComponent::refuseIfPlaying()
    {
        // En plein mix, un clic de trop ne doit pas couper le morceau qui passe.
        if (! engine.getDeckState (deck.getIndex()).playing)
            return false;

        notice = fr ("Le ") + deck.getName() + fr (" joue : mettez-le en pause pour changer de morceau.");
        noticeUntil = juce::Time::getMillisecondCounter() + 4000;
        repaint();
        return true;
    }

    void DeckComponent::deckChanged (Deck&)
    {
        updateControls();
        repaint();
    }

    void DeckComponent::timerCallback()
    {
        const auto previous = playback;
        playback = engine.getDeckState (deck.getIndex());

        const bool atCue = playback.hasTrack && std::abs (playback.position - playback.cuePoint) < 0.02;
        playButton.setShowsPause (playback.playing);
        playButton.setLit (playback.playing);
        cueButton.setLit (atCue && ! playback.playing);

        const bool canPlay = playback.hasTrack;
        playButton.setEnabled (canPlay);
        cueButton.setEnabled (canPlay);
        ejectButton.setEnabled (deck.getState() != Deck::State::empty && ! playback.playing);

        if (deck.getState() == Deck::State::loading
            || std::abs (previous.position - playback.position) > 1.0e-4
            || previous.playing != playback.playing
            || std::abs (previous.cuePoint - playback.cuePoint) > 1.0e-4
            || previous.hasTrack != playback.hasTrack
            || (notice.isNotEmpty() && juce::Time::getMillisecondCounter() >= noticeUntil))
        {
            if (juce::Time::getMillisecondCounter() >= noticeUntil)
                notice.clear();

            repaint();
        }
    }

    void DeckComponent::updateControls()
    {
        const auto state = deck.getState();

        ejectButton.setEnabled (state != Deck::State::empty);
        ejectButton.setButtonText (state == Deck::State::loading ? fr ("Annuler") : fr ("Éjecter"));

        const bool loaded = state == Deck::State::loaded;
        cueButton.setVisible (loaded);
        playButton.setVisible (loaded);

        switch (state)
        {
            case Deck::State::empty:   setDescription (fr ("Vide")); break;
            case Deck::State::loading: setDescription (fr ("Chargement de ") + deck.getFile().getFileName()); break;
            case Deck::State::loaded:  setDescription (deck.getFile().getFileName()); break;
            case Deck::State::failed:  setDescription (deck.getErrorMessage()); break;
        }
    }
}
