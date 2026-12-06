// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

namespace docdj
{
    /** Gros bouton de transport (PLAY/PAUSE ou CUE), dessiné à la main pour ne pas dépendre
        des polices du système. Il signale l'appui ET le relâchement : le CUE en a besoin. */
    class TransportButton final : public juce::Button
    {
    public:
        enum class Kind { playPause, cue };

        TransportButton (Kind kind, juce::Colour accentColour);

        /** Appelé avec true à l'appui, false au relâchement. */
        std::function<void (bool pressed)> onPressChanged;

        /** Allume le bouton (lecture en cours, ou position sur le point CUE). */
        void setLit (bool shouldBeLit);

        /** Pour PLAY/PAUSE : dessine le symbole pause (lecture en cours) ou lecture. */
        void setShowsPause (bool shouldShowPause);

    private:
        void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

        const Kind kind;
        const juce::Colour accent;
        bool lit = false;
        bool showsPause = false;
        bool pressed = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportButton)
    };
}
