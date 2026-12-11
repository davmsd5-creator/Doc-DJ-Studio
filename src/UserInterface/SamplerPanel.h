// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include <juce_gui_basics/juce_gui_basics.h>

#include "UserInterface/AppServices.h"

namespace docdj
{
    /** Panneau SAMPLER (étape 17 bis) : 8 pads. Clic = jouer (encore = rejouer du début),
        clic droit = charger un son, son de départ, vider ; on peut aussi glisser un fichier sur un pad.
        Les sons choisis sont gardés d'un lancement à l'autre. */
    class SamplerPanel final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        explicit SamplerPanel (AppServices& services);
        void paint (juce::Graphics&) override;
        void resized() override;

        bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
        void filesDropped (const juce::StringArray& files, int x, int y) override;

    private:
        void timerCallback() override;
        void showMenu (int slot);
        void loadSlot (int slot, const juce::String& source, bool save);

        AppServices& services;
        std::array<juce::TextButton, 8> pads;
        juce::Slider volume;
        std::unique_ptr<juce::FileChooser> chooser;

        JUCE_DECLARE_NON_COPYABLE (SamplerPanel)
    };
}
