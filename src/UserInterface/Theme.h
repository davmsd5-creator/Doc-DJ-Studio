// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_graphics/juce_graphics.h>

namespace docdj::theme
{
    // Identité visuelle DOC : fond très sombre, Deck A bleu, Deck B rose-rouge.
    inline const juce::Colour background    { 0xff0b0c10 };
    inline const juce::Colour panel         { 0xff14161c };
    inline const juce::Colour panelRaised   { 0xff1c1f27 };
    inline const juce::Colour border        { 0xff2a2e38 };
    inline const juce::Colour textPrimary   { 0xffe9ebef };
    inline const juce::Colour textSecondary { 0xff8d95a3 };
    inline const juce::Colour deckA         { 0xff2f8cff };
    inline const juce::Colour deckB         { 0xffff3d7a };
    inline const juce::Colour accent        { 0xff2f8cff };
    inline const juce::Colour neutral       { 0xff9aa3b2 };
    inline const juce::Colour error         { 0xffff6b57 };

    inline constexpr float cornerRadius = 8.0f;
    inline constexpr int   gap          = 6;
}
