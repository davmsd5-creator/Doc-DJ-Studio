// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace docdj
{
    /** Contenu de la fenêtre « À propos » : version, licence et lien vers le code source. */
    class AboutComponent final : public juce::Component
    {
    public:
        AboutComponent();

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        juce::Label title, version, description, licence, juceInfo;
        juce::HyperlinkButton sourceLink;
        juce::TextButton closeButton;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AboutComponent)
    };
}
