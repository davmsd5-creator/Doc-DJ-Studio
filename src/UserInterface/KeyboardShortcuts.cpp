// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/KeyboardShortcuts.h"

#include "Core/Text.h"
#include "Settings/AppSettings.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    KeyboardShortcuts::KeyboardShortcuts (AppSettings* appSettings) : settings (appSettings)
    {
        keys.resize ((size_t) getNumActions());
        const auto saved = settings != nullptr ? settings->getString ("keys") : juce::String();
        if (saved.isEmpty())
        {
            resetToDefaults();
            return;
        }
        for (const auto& item : juce::StringArray::fromTokens (saved, "\n", {}))
        {
            const auto action = item.upToFirstOccurrenceOf ("=", false, false).getIntValue();
            const auto key = juce::KeyPress::createFromDescription (item.fromFirstOccurrenceOf ("=", false, false));
            if (action >= 0 && action < getNumActions() && key.isValid())
                keys[(size_t) action] = key;
        }
    }

    KeyboardShortcuts::Action KeyboardShortcuts::getAction (int action) noexcept
    {
        const auto perDeck = getNumActions() / 2;
        const auto deck = action / perDeck, i = action % perDeck;
        if (i < 32)
            return { deck, i / 8, i % 8 };
        return { deck, playPause + (i - 32), 0 };
    }

    juce::String KeyboardShortcuts::getActionName (int action)
    {
        const auto a = getAction (action);
        juce::String name = a.deck == 0 ? "Deck A · " : "Deck B · ";
        static const char* stemNames[] = { "VOCAL", "MELODY", "BASS", "ACAPELLA", "KICK", "HI-HAT", "FX", "INSTRUMENTAL" };
        switch (a.kind)
        {
            case hotCuePad:  return name + "CUE " + juce::String (a.index + 1);
            case stemsPad:   return name + "STEMS " + juce::String (a.index + 1) + " (" + stemNames[a.index] + ")";
            case stemsFxPad: return name + "STEMS+FX " + juce::String (a.index + 1);
            case samplerPad: return name + "SAMPLER " + juce::String (a.index + 1);
            case playPause:  return name + "PLAY / PAUSE";
            case cue:        return name + "CUE";
            case sync:       return name + "SYNC";
            default:         return name;
        }
    }

    void KeyboardShortcuts::setKey (int action, const juce::KeyPress& key)
    {
        if (action < 0 || action >= getNumActions())
            return;
        if (key.isValid())
            for (auto& k : keys)
                if (k == key)
                    k = {};
        keys[(size_t) action] = key;
        save();
    }

    void KeyboardShortcuts::resetToDefaults()
    {
        for (auto& k : keys)
            k = {};
        keys[0] = juce::KeyPress ('q');   // Q : CUE 1 du Deck A
        save();
    }

    int KeyboardShortcuts::findAction (const juce::KeyPress& key) const
    {
        for (size_t i = 0; i < keys.size(); ++i)
            if (keys[i].isValid() && keys[i] == key)
                return (int) i;
        // Lettre sans majuscule : Q et q ne font qu'une touche.
        if (key.getModifiers().isShiftDown() || key.getTextCharacter() != 0)
        {
            const juce::KeyPress plain (juce::CharacterFunctions::toLowerCase (key.getTextCharacter() != 0 ? key.getTextCharacter()
                                                                                                          : (juce::juce_wchar) key.getKeyCode()),
                                        key.getModifiers().withoutFlags (juce::ModifierKeys::shiftModifier), 0);
            for (size_t i = 0; i < keys.size(); ++i)
                if (keys[i].isValid() && keys[i] == plain)
                    return (int) i;
        }
        return -1;
    }

    void KeyboardShortcuts::save()
    {
        if (settings == nullptr)
            return;
        juce::StringArray items;
        for (size_t i = 0; i < keys.size(); ++i)
            if (keys[i].isValid())
                items.add (juce::String ((int) i) + "=" + keys[i].getTextDescription());
        settings->setString ("keys", items.isEmpty() ? juce::String ("none") : items.joinIntoString ("\n"));
        settings->save();
    }

    // ------------------------------------------------------------------ fenêtre

    KeyboardShortcutsComponent::KeyboardShortcutsComponent (KeyboardShortcuts& s) : shortcuts (s)
    {
        list.setRowHeight (22);
        list.setColour (juce::ListBox::backgroundColourId, theme::panel);
        addAndMakeVisible (list);
        auto setUp = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> click)
        {
            b.setButtonText (text);
            ui::styleButton (b, theme::accent, 12.0f);
            b.onClick = std::move (click);
            addAndMakeVisible (b);
        };
        setUp (change, fr ("Changer la touche"), [this]
        {
            waiting = list.getSelectedRow();
            grabKeyboardFocus();
            repaint();
        });
        setUp (clear, fr ("Aucune touche"), [this]
        {
            shortcuts.setKey (list.getSelectedRow(), {});
            list.repaint();
        });
        setUp (defaults, fr ("Par défaut (Q = CUE 1 du Deck A)"), [this]
        {
            shortcuts.resetToDefaults();
            list.repaint();
        });
        setWantsKeyboardFocus (true);
        list.selectRow (0);
        setSize (520, 560);
    }

    void KeyboardShortcutsComponent::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);
        g.setColour (waiting >= 0 ? theme::error : theme::textSecondary);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (waiting >= 0 ? fr ("Appuyez sur la touche pour : ") + KeyboardShortcuts::getActionName (waiting) + fr (" (Échap : annuler)")
                                 : fr ("Choisissez une action, puis « Changer la touche ». Les touches ne marchent pas quand on écrit (recherche, BPM)."),
                    getLocalBounds().removeFromTop (30).reduced (10, 0), juce::Justification::centredLeft, true);
    }

    void KeyboardShortcutsComponent::resized()
    {
        auto area = getLocalBounds().reduced (10);
        area.removeFromTop (24);
        auto bottom = area.removeFromBottom (28);
        change.setBounds (bottom.removeFromLeft (150).reduced (2, 0));
        clear.setBounds (bottom.removeFromLeft (120).reduced (2, 0));
        defaults.setBounds (bottom.reduced (2, 0));
        area.removeFromBottom (6);
        list.setBounds (area);
    }

    bool KeyboardShortcutsComponent::keyPressed (const juce::KeyPress& key)
    {
        if (waiting < 0)
            return false;
        if (key != juce::KeyPress (juce::KeyPress::escapeKey))
        {
            const auto lower = key.getTextCharacter() != 0
                                   ? juce::KeyPress (juce::CharacterFunctions::toLowerCase (key.getTextCharacter()),
                                                     key.getModifiers().withoutFlags (juce::ModifierKeys::shiftModifier), 0)
                                   : key;
            shortcuts.setKey (waiting, lower);
        }
        waiting = -1;
        list.repaint();
        repaint();
        return true;
    }

    void KeyboardShortcutsComponent::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
    {
        if (selected)
            g.fillAll (theme::accent.withAlpha (0.25f));
        g.setFont (juce::FontOptions (13.0f));
        g.setColour (theme::textPrimary);
        g.drawText (KeyboardShortcuts::getActionName (row), 8, 0, width - 150, height, juce::Justification::centredLeft, true);
        const auto key = shortcuts.getKey (row);
        g.setColour (key.isValid() ? juce::Colour (0xffffd93d) : theme::textSecondary);
        g.drawText (key.isValid() ? key.getTextDescriptionWithIcons() : juce::String::fromUTF8 ("—"), width - 140, 0, 132, height,
                    juce::Justification::centredRight, true);
    }

    void KeyboardShortcutsComponent::listBoxItemClicked (int, const juce::MouseEvent&)
    {
        waiting = -1;
        repaint();
    }

    void KeyboardShortcutsComponent::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
    {
        waiting = row;
        grabKeyboardFocus();
        repaint();
    }
}
