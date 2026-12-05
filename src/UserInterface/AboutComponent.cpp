// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/AboutComponent.h"
#include "UserInterface/Theme.h"
#include "Core/BuildInfo.h"
#include "Core/Text.h"

namespace docdj
{
    AboutComponent::AboutComponent()
        : sourceLink (fr ("Voir le code source sur GitHub"), juce::URL (build::sourceUrl))
    {
        auto setUp = [this] (juce::Label& label, const juce::String& text, float size, bool bold, juce::Colour colour)
        {
            label.setText (text, juce::dontSendNotification);
            label.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
            label.setColour (juce::Label::textColourId, colour);
            label.setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (label);
        };

        setUp (title, build::productName, 24.0f, true, theme::textPrimary);
        setUp (version, fr ("Version ") + build::version + fr (" · ") + fr (build::milestone),
               14.0f, false, theme::textSecondary);
        setUp (description, fr ("Logiciel DJ personnel de DOC ART, pour Windows et macOS."),
               14.0f, false, theme::textPrimary);
        setUp (licence, fr ("Logiciel libre sous licence GNU AGPL v3 : le code source est public."),
               14.0f, false, theme::textPrimary);
        setUp (juceInfo, fr ("Construit avec JUCE ") + build::juceVersion + fr (" (licence AGPLv3)."),
               13.0f, false, theme::textSecondary);

        sourceLink.setFont (juce::FontOptions (14.0f), false, juce::Justification::centredLeft);
        sourceLink.setTooltip (build::sourceUrl);
        addAndMakeVisible (sourceLink);

        closeButton.setButtonText (fr ("Fermer"));
        closeButton.onClick = [this]
        {
            if (auto* dialog = findParentComponentOfClass<juce::DialogWindow>())
                dialog->exitModalState (0);
        };
        addAndMakeVisible (closeButton);

        setSize (520, 236);
    }

    void AboutComponent::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);
    }

    void AboutComponent::resized()
    {
        auto r = getLocalBounds().reduced (24, 18);

        title.setBounds (r.removeFromTop (34));
        version.setBounds (r.removeFromTop (22));
        r.removeFromTop (8);
        description.setBounds (r.removeFromTop (22));
        licence.setBounds (r.removeFromTop (22));
        sourceLink.setBounds (r.removeFromTop (24));
        juceInfo.setBounds (r.removeFromTop (22));

        closeButton.setBounds (r.removeFromBottom (30).removeFromRight (110));
    }
}
