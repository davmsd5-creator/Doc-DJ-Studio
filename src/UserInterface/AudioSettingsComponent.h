// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "AudioEngine/AudioEngine.h"

namespace docdj
{
    /** Contenu de la fenêtre « Settings » : choix de la sortie audio et son de test.

        Le son de test s'arrête dès que la fenêtre se ferme.
    */
    class AudioSettingsComponent final : public juce::Component,
                                         private juce::ComponentListener,
                                         private juce::Timer
    {
    public:
        explicit AudioSettingsComponent (AudioEngine& engine);
        ~AudioSettingsComponent() override;

        /** Coupe le son de test tout de suite (appelé dès qu'on ferme la fenêtre). */
        void stopTestTone() { setTestTone (false); }

        void paint (juce::Graphics&) override;
        void resized() override;
        void childBoundsChanged (juce::Component* child) override;

    private:
        void componentChildrenChanged (juce::Component& component) override;
        void timerCallback() override;

        void setTestTone (bool shouldBeOn);
        void updateTestToneButton();
        int getPreferredHeight() const;

        AudioEngine& engine;
        juce::Label title, deviceHelp, toneHelp;
        juce::AudioDeviceSelectorComponent deviceSelector;
        juce::TextButton testToneButton, closeButton;
        bool testToneOn = false;
        std::uint32_t restartCountWhenToneStarted = 0;
        bool isResizing = false;
        int dividerY = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSettingsComponent)
    };

    /** Fenêtre « Settings » (non bloquante). Sa fermeture est confiée à son propriétaire. */
    class AudioSettingsWindow final : public juce::DialogWindow
    {
    public:
        AudioSettingsWindow (AudioEngine& engine,
                             juce::Component& componentToCentreAround,
                             std::function<void()> onCloseRequested);

        void closeButtonPressed() override;
        bool escapeKeyPressed() override;

    private:
        std::function<void()> onCloseRequested;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSettingsWindow)
    };
}
