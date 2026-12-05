// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace docdj
{
    /** Barre d'état en bas de la fenêtre : version, système, état de l'audio. */
    class StatusBar final : public juce::Component
    {
    public:
        StatusBar();

        void paint (juce::Graphics&) override;

        const juce::String& getVersionText() const noexcept { return versionText; }
        const juce::String& getSystemText() const noexcept  { return systemText; }
        const juce::String& getAudioText() const noexcept   { return audioText; }

    private:
        juce::String versionText, systemText, audioText;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StatusBar)
    };
}
