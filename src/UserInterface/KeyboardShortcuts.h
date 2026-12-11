// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace docdj
{
    class AppSettings;

    /** Raccourcis clavier : une touche par action (pads des 4 onglets, PLAY, CUE, SYNC des 2 decks).
        Par défaut, seule la touche Q est prise : CUE 1 du Deck A. Le reste se règle dans la fenêtre
        CLAVIER, et tout est gardé dans les réglages. */
    class KeyboardShortcuts
    {
    public:
        enum Kind { hotCuePad = 0, stemsPad, stemsFxPad, samplerPad, playPause, cue, sync };
        struct Action
        {
            int deck, kind, index;
        };

        explicit KeyboardShortcuts (AppSettings* settings);

        static int getNumActions() noexcept { return 2 * (4 * 8 + 3); }
        static Action getAction (int action) noexcept;
        static juce::String getActionName (int action);

        juce::KeyPress getKey (int action) const { return keys[(size_t) action]; }
        void setKey (int action, const juce::KeyPress& key);   // la touche quitte l'action qui l'avait
        void resetToDefaults();
        int findAction (const juce::KeyPress& key) const;     // -1 : aucune

    private:
        void save();
        AppSettings* settings;
        std::vector<juce::KeyPress> keys;
    };

    /** Fenêtre CLAVIER : la liste des actions, « Changer » puis appuyer sur la touche voulue. */
    class KeyboardShortcutsComponent final : public juce::Component, private juce::ListBoxModel
    {
    public:
        explicit KeyboardShortcutsComponent (KeyboardShortcuts& shortcuts);
        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress& key) override;

    private:
        int getNumRows() override { return KeyboardShortcuts::getNumActions(); }
        void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
        void listBoxItemClicked (int row, const juce::MouseEvent&) override;
        void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

        KeyboardShortcuts& shortcuts;
        juce::ListBox list { "keys", this };
        juce::TextButton change, clear, defaults;
        int waiting = -1;   // action qui attend sa touche
    };
}
