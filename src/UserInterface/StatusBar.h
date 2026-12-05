// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"

namespace docdj
{
    /** Barre d'état en bas de la fenêtre.

        À gauche : version, système et processeur. À droite : l'état réel de la
        sortie audio (périphérique, fréquence, tampon, latence, charge, décrochages),
        mis à jour deux fois par seconde. La bulle d'aide donne le détail.
    */
    class StatusBar final : public juce::Component,
                            public juce::SettableTooltipClient,
                            private juce::Timer
    {
    public:
        explicit StatusBar (AudioEngine& engine);
        ~StatusBar() override;

        void paint (juce::Graphics&) override;

        const juce::String& getVersionText() const noexcept { return versionText; }
        const juce::String& getSystemText() const noexcept  { return systemText; }
        const juce::String& getAudioText() const noexcept   { return audioText; }

    private:
        void timerCallback() override;
        void updateAudioStatus();

        AudioEngine& engine;
        juce::String versionText, systemText, audioText;
        bool audioIsHealthy = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StatusBar)
    };
}
