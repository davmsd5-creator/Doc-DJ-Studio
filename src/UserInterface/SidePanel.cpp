// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/SidePanel.h"

#include "Settings/AppSettings.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    SidePanel::SidePanel (AppSettings* appSettings, std::array<std::pair<juce::String, juce::Component*>, 3> sidePages)
        : settings (appSettings), pages (std::move (sidePages))
    {
        for (int i = 0; i < (int) pages.size(); ++i)
        {
            auto& b = buttons[(size_t) i];
            b.setButtonText (pages[(size_t) i].first);
            ui::styleButton (b, theme::accent, 11.0f);
            b.onClick = [this, i] { showPage (i); };
            addAndMakeVisible (b);
            addChildComponent (pages[(size_t) i].second);
        }
        showPage (settings != nullptr ? settings->getString ("ui.sidePage", "0").getIntValue() : 0);
    }

    void SidePanel::showPage (int index)
    {
        current = juce::jlimit (0, (int) pages.size() - 1, index);
        for (int i = 0; i < (int) pages.size(); ++i)
        {
            pages[(size_t) i].second->setVisible (i == current);
            buttons[(size_t) i].setToggleState (i == current, juce::dontSendNotification);
        }
        if (settings != nullptr)
        {
            settings->setString ("ui.sidePage", juce::String (current));
            settings->save();
        }
        resized();
        repaint();
    }

    void SidePanel::paint (juce::Graphics& g)
    {
        // La banque de samples n'a pas de cadre à elle : on le dessine ici.
        if (current == 0)
            ui::paintPanel (g, getLocalBounds().withTrimmedTop (26), theme::accent, {});
    }

    void SidePanel::resized()
    {
        auto area = getLocalBounds();
        auto tabs = area.removeFromTop (26).reduced (theme::gap / 2, 2);
        const auto w = tabs.getWidth() / (int) buttons.size();
        for (auto& b : buttons)
            b.setBounds (tabs.removeFromLeft (w).reduced (1, 0));
        for (int i = 0; i < (int) pages.size(); ++i)
            pages[(size_t) i].second->setBounds (i == 0 ? ui::panelContent (area, false) : area);
    }
}
