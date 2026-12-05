// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/DeckComponent.h"
#include "UserInterface/Theme.h"
#include "Core/Text.h"

namespace docdj
{
    namespace
    {
        constexpr int headerHeight = 30;
        constexpr int footerHeight = 18;

        juce::Rectangle<int> contentArea (juce::Rectangle<int> bounds)
        {
            return bounds.reduced (theme::gap / 2).reduced (14, 8);
        }
    }

    DeckComponent::DeckComponent (Deck& deckToShow, DeckManager& deckManager, juce::Colour accentColour)
        : deck (deckToShow),
          manager (deckManager),
          accent (accentColour),
          supportedFormats (describeSupportedFormats (deckManager.getFormats()))
    {
        setTitle (deck.getName());

        loadButton.setButtonText (fr ("Charger…"));
        loadButton.setTooltip (fr ("Choisir un morceau. Vous pouvez aussi le glisser ici depuis un dossier."));
        loadButton.onClick = [this] { chooseFile(); };
        addAndMakeVisible (loadButton);

        ejectButton.setButtonText (fr ("Éjecter"));
        ejectButton.setTooltip (fr ("Retirer le morceau du deck"));
        ejectButton.onClick = [this] { deck.eject(); };
        addAndMakeVisible (ejectButton);

        deck.addListener (this);
        updateControls();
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

        // Rappel honnête : ce deck ne sait pas encore jouer.
        g.setColour (theme::textSecondary.withAlpha (0.7f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (fr ("Lecture, Cue et pitch : à partir de l'étape 5"),
                    area.removeFromBottom (footerHeight), juce::Justification::centredLeft, true);

        area.removeFromTop (6);

        switch (deck.getState())
        {
            case Deck::State::empty:   paintEmpty (g, area);   break;
            case Deck::State::loading: paintLoading (g, area); break;
            case Deck::State::loaded:  paintLoaded (g, area);  break;
            case Deck::State::failed:  paintFailed (g, area);  break;
        }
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

    void DeckComponent::resized()
    {
        auto header = contentArea (getLocalBounds()).removeFromTop (headerHeight);

        loadButton.setBounds (header.removeFromRight (100).withSizeKeepingCentre (100, 26));
        header.removeFromRight (8);
        ejectButton.setBounds (header.removeFromRight (84).withSizeKeepingCentre (84, 26));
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
        manager.setLastBrowseFolder (file.getParentDirectory());
        deck.load (file);
    }

    void DeckComponent::deckChanged (Deck&)
    {
        updateControls();
        repaint();
    }

    void DeckComponent::timerCallback()
    {
        repaint();
    }

    void DeckComponent::updateControls()
    {
        const auto state = deck.getState();

        ejectButton.setEnabled (state != Deck::State::empty);
        ejectButton.setButtonText (state == Deck::State::loading ? fr ("Annuler") : fr ("Éjecter"));

        // La barre d'avancement se redessine pendant le chargement seulement.
        if (state == Deck::State::loading)
            startTimerHz (20);
        else
            stopTimer();

        switch (state)
        {
            case Deck::State::empty:   setDescription (fr ("Vide")); break;
            case Deck::State::loading: setDescription (fr ("Chargement de ") + deck.getFile().getFileName()); break;
            case Deck::State::loaded:  setDescription (deck.getFile().getFileName()); break;
            case Deck::State::failed:  setDescription (deck.getErrorMessage()); break;
        }
    }
}
