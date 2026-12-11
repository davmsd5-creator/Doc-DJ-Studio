// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/TopBar.h"
#include "UserInterface/Theme.h"
#include "Core/BuildInfo.h"
#include "Core/Text.h"

namespace docdj
{
    namespace
    {
        struct TabInfo
        {
            const char* name;
            bool isCurrentScreen;
            const char* plannedWork;
        };

        constexpr TabInfo tabInfos[] {
            { "Decks",    true,  "" },
        };
    }

    TopBar::TopBar()
    {
        for (const auto& info : tabInfos)
        {
            auto* tab = tabs.add (new juce::Label ({}, info.name));
            tab->setFont (juce::FontOptions (14.0f, info.isCurrentScreen ? juce::Font::bold : juce::Font::plain));
            tab->setJustificationType (juce::Justification::centred);
            tab->setColour (juce::Label::textColourId,
                            info.isCurrentScreen ? theme::textPrimary : theme::textSecondary.withAlpha (0.55f));
            tab->setTooltip (info.isCurrentScreen ? fr ("Écran actuel")
                                                  : fr ("À venir : ") + fr (info.plannedWork));
            addAndMakeVisible (tab);
        }

        // « Library », « MIDI » et « Settings » sont de vrais boutons, dessinés comme les onglets.
        for (auto* button : { &libraryButton, &midiButton, &keysButton })
        {
            button->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
            button->setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
            button->setColour (juce::TextButton::textColourOffId, theme::textPrimary);
            button->setMouseCursor (juce::MouseCursor::PointingHandCursor);
            addAndMakeVisible (button);
        }
        libraryButton.setButtonText ("Library");
        libraryButton.setTooltip (fr ("Agrandir ou réduire la bibliothèque"));
        libraryButton.onClick = [this] { if (onLibraryClicked) onLibraryClicked(); };
        midiButton.setButtonText ("MIDI");
        midiButton.setTooltip (fr ("Contrôleurs MIDI : DDJ-FLX10, MIDI Learn"));
        midiButton.onClick = [this] { if (onMidiClicked) onMidiClicked(); };
        keysButton.setButtonText (fr ("Clavier"));
        keysButton.setTooltip (fr ("Raccourcis clavier (Q = CUE 1 du Deck A par défaut)"));
        keysButton.onClick = [this] { if (onKeysClicked) onKeysClicked(); };

        settingsButton.setButtonText ("Settings");
        settingsButton.setTooltip (fr ("Réglages audio : sortie, fréquence, tampon, son de test"));
        settingsButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        settingsButton.setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        settingsButton.setColour (juce::TextButton::textColourOffId, theme::textPrimary);
        settingsButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        settingsButton.onClick = [this]
        {
            if (onSettingsClicked)
                onSettingsClicked();
        };
        addAndMakeVisible (settingsButton);

        clock.setFont (juce::FontOptions (14.0f));
        clock.setJustificationType (juce::Justification::centredRight);
        clock.setColour (juce::Label::textColourId, theme::textPrimary);
        clock.setTooltip (fr ("Heure de l'ordinateur"));
        addAndMakeVisible (clock);

        aboutButton.setButtonText (fr ("À propos"));
        aboutButton.setTooltip (fr ("Version, licence et code source"));
        aboutButton.onClick = [this]
        {
            if (onAboutClicked)
                onAboutClicked();
        };
        addAndMakeVisible (aboutButton);

        updateClock();
        startTimerHz (4);
    }

    TopBar::~TopBar()
    {
        stopTimer();
    }

    void TopBar::paint (juce::Graphics& g)
    {
        g.setColour (theme::panel);
        g.fillRect (getLocalBounds());

        g.setColour (theme::border);
        g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

        // Logo DOC : un anneau rose-rouge et le nom de l'application.
        auto logo = logoArea.reduced (14, 0);
        const auto ring = logo.removeFromLeft (22).withSizeKeepingCentre (18, 18).toFloat();
        g.setColour (theme::deckB);
        g.drawEllipse (ring.reduced (1.5f), 3.0f);
        g.fillEllipse (ring.withSizeKeepingCentre (6.0f, 6.0f));

        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText (build::productName, logo.withTrimmedLeft (8), juce::Justification::centredLeft, true);

        // L'onglet de l'écran actuel est souligné.
        if (auto* current = tabs.getFirst())
        {
            g.setColour (theme::accent);
            g.fillRect (current->getBounds().removeFromBottom (3).reduced (12, 0));
        }
    }

    void TopBar::resized()
    {
        auto r = getLocalBounds();
        logoArea = r.removeFromLeft (200);

        aboutButton.setBounds (r.removeFromRight (112).reduced (8, 8));
        clock.setBounds (r.removeFromRight (90));

        r.removeFromLeft (8);
        for (auto* tab : tabs)
            tab->setBounds (r.removeFromLeft (96));

        // Hauteur 24 : le texte du bouton a la même taille que celui des onglets.
        libraryButton.setBounds (r.removeFromLeft (96).withSizeKeepingCentre (88, 24));
        midiButton.setBounds (r.removeFromLeft (96).withSizeKeepingCentre (88, 24));
        keysButton.setBounds (r.removeFromLeft (96).withSizeKeepingCentre (88, 24));
        settingsButton.setBounds (r.removeFromLeft (96).withSizeKeepingCentre (88, 24));
    }

    void TopBar::timerCallback()
    {
        updateClock();
    }

    void TopBar::updateClock()
    {
        const auto now = juce::Time::getCurrentTime().formatted ("%H:%M:%S");

        if (now != clock.getText())
            clock.setText (now, juce::dontSendNotification);
    }
}
