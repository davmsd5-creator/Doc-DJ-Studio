// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/AudioSettingsComponent.h"
#include "UserInterface/Theme.h"
#include "Core/Text.h"

namespace docdj
{
    namespace
    {
        constexpr int contentWidth = 580;
        constexpr int margin = 20;

        // Le choix de sortie de JUCE a son propre bouton « Test » : un bip à −6 dBFS
        // ajouté par JUCE, qui ne passe pas par notre moteur. On le cache : le seul
        // son de test est le nôtre, plus doux, qui vérifie vraiment notre chemin audio.
        void hideJuceTestButton (juce::Component& parent)
        {
            for (auto* child : parent.getChildren())
            {
                if (auto* button = dynamic_cast<juce::TextButton*> (child))
                    if (button->isVisible() && button->getButtonText() == TRANS ("Test"))
                        button->setVisible (false);

                hideJuceTestButton (*child);
            }
        }
    }

    AudioSettingsComponent::AudioSettingsComponent (AudioEngine& audioEngine)
        : engine (audioEngine),
          deviceSelector (audioEngine.getDeviceManager(),
                          0, 0,                              // pas d'entrée audio
                          AudioRenderer::masterChannels,     // Master sur 1-2, casque sur 3-4
                          AudioRenderer::maxOutputChannels,
                          false, false,                      // MIDI : étape 18
                          true,                              // canaux par paires stéréo
                          false)                             // tous les réglages visibles
    {
        auto setUpLabel = [this] (juce::Label& label, const juce::String& text, float size, bool bold, juce::Colour colour)
        {
            label.setText (text, juce::dontSendNotification);
            label.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
            label.setColour (juce::Label::textColourId, colour);
            label.setJustificationType (juce::Justification::topLeft);
            label.setMinimumHorizontalScale (1.0f);   // un texte long passe à la ligne au lieu d'être écrasé
            label.setBorderSize ({});
            addAndMakeVisible (label);
        };

        setUpLabel (title, fr ("Sortie audio"), 18.0f, true, theme::textPrimary);
        setUpLabel (deviceHelp,
                    fr ("Choisissez la carte son ou le contrôleur (par exemple le DDJ-FLX10). "
                        "Sorties 1-2 : Master. Sorties 3-4 : casque, si la carte en a 4."),
                    13.0f, false, theme::textSecondary);
        setUpLabel (toneHelp,
                    fr ("Un « la » (440 Hz) à −18 dBFS sur la sortie Master. Baissez le volume "
                        "avant d'essayer. Il s'arrête si la sortie ou ses réglages changent."),
                    13.0f, false, theme::textSecondary);

        deviceSelector.addComponentListener (this);
        addAndMakeVisible (deviceSelector);
        hideJuceTestButton (deviceSelector);

        testToneButton.onClick = [this] { setTestTone (! testToneOn); };
        addAndMakeVisible (testToneButton);

        closeButton.setButtonText (fr ("Fermer"));
        closeButton.onClick = [this]
        {
            if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
                window->closeButtonPressed();
        };
        addAndMakeVisible (closeButton);

        // Le sélecteur de JUCE calcule lui-même sa hauteur d'après son contenu.
        deviceSelector.setBounds (0, 0, contentWidth - 2 * margin, 100);
        setSize (contentWidth, getPreferredHeight());

        updateTestToneButton();
        startTimerHz (4);
    }

    AudioSettingsComponent::~AudioSettingsComponent()
    {
        stopTimer();
        deviceSelector.removeComponentListener (this);

        // Fermer la fenêtre arrête toujours le son de test (la commande est sans effet s'il est déjà coupé).
        engine.setTestToneEnabled (false);
    }

    void AudioSettingsComponent::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);

        g.setColour (theme::border);
        g.drawHorizontalLine (dividerY, (float) margin, (float) (getWidth() - margin));
    }

    int AudioSettingsComponent::getPreferredHeight() const
    {
        return 16 + 26 + 36 + 4 + deviceSelector.getHeight() + 16 + 44 + 12 + 30 + 16;
    }

    void AudioSettingsComponent::resized()
    {
        const juce::ScopedValueSetter<bool> resizing (isResizing, true);

        auto r = getLocalBounds().reduced (margin, 16);

        title.setBounds (r.removeFromTop (26));
        deviceHelp.setBounds (r.removeFromTop (36));
        r.removeFromTop (4);
        deviceSelector.setBounds (r.removeFromTop (deviceSelector.getHeight()));

        dividerY = r.getY() + 8;
        r.removeFromTop (16);

        auto toneRow = r.removeFromTop (44);
        testToneButton.setBounds (toneRow.removeFromLeft (150).withSizeKeepingCentre (150, 30));
        toneRow.removeFromLeft (14);
        toneHelp.setBounds (toneRow.withSizeKeepingCentre (toneRow.getWidth(), 34));

        closeButton.setBounds (r.removeFromBottom (30).removeFromRight (110));
    }

    void AudioSettingsComponent::childBoundsChanged (juce::Component* child)
    {
        // Le sélecteur change de hauteur selon le pilote choisi : la fenêtre suit.
        if (! isResizing && child == &deviceSelector)
            setSize (getWidth(), getPreferredHeight());
    }

    void AudioSettingsComponent::componentChildrenChanged (juce::Component& component)
    {
        // Le sélecteur recrée ses réglages quand on change de pilote.
        if (&component == &deviceSelector)
            hideJuceTestButton (deviceSelector);
    }

    void AudioSettingsComponent::timerCallback()
    {
        updateTestToneButton();
    }

    void AudioSettingsComponent::setTestTone (bool shouldBeOn)
    {
        if (shouldBeOn != testToneOn)
        {
            const auto restartCount = engine.getRestartCount();

            if (engine.setTestToneEnabled (shouldBeOn))
            {
                testToneOn = shouldBeOn;
                restartCountWhenToneStarted = restartCount;
            }
        }

        updateTestToneButton();
    }

    void AudioSettingsComponent::updateTestToneButton()
    {
        const auto status = engine.getStatus();
        const bool canPlay = status.isOpen && status.isRunning;

        // La sortie a redémarré (autre sortie, autre réglage) ou a disparu (contrôleur
        // débranché...) : le moteur a déjà coupé le son, le bouton revient à l'arrêt.
        // La commande d'arrêt est renvoyée au cas où un « marche » serait arrivé juste après.
        if (testToneOn && (! canPlay || engine.getRestartCount() != restartCountWhenToneStarted)
              && engine.setTestToneEnabled (false))
            testToneOn = false;

        testToneButton.setEnabled (canPlay);
        testToneButton.setButtonText (testToneOn ? fr ("Arrêter le son") : fr ("Son de test"));
        testToneButton.setTooltip (canPlay ? juce::String() : fr ("Aucune sortie audio n'est ouverte"));

        if (testToneOn)
            testToneButton.setColour (juce::TextButton::buttonColourId, theme::accent);
        else
            testToneButton.removeColour (juce::TextButton::buttonColourId);
    }

    //==============================================================================
    AudioSettingsWindow::AudioSettingsWindow (AudioEngine& engine,
                                              juce::Component& componentToCentreAround,
                                              std::function<void()> onClose)
        : juce::DialogWindow (fr ("Réglages audio"), theme::background, true, true),
          onCloseRequested (std::move (onClose))
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new AudioSettingsComponent (engine), true);
        setResizable (false, false);
        centreAroundComponent (&componentToCentreAround, getWidth(), getHeight());
        setVisible (true);
    }

    void AudioSettingsWindow::closeButtonPressed()
    {
        if (auto* content = dynamic_cast<AudioSettingsComponent*> (getContentComponent()))
            content->stopTestTone();

        if (onCloseRequested)
            onCloseRequested();
    }

    bool AudioSettingsWindow::escapeKeyPressed()
    {
        // Par défaut, JUCE cache seulement la fenêtre : ici, Échap la ferme vraiment.
        closeButtonPressed();
        return true;
    }
}
