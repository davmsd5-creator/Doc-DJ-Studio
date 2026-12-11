// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"
#include "UserInterface/AppServices.h"

namespace docdj
{
    class SampleLibrary;

    /** Zone de performance d'un deck : 4 onglets de 8 pads, propres à ce deck.
        - HOT CUES : CUE 1 à 8 (clic = poser ou sauter ; Maj+clic ou clic droit = effacer).
        - STEMS : VOCAL, MELODY, BASS, ACAPELLA, KICK, HI-HAT, FX (effet sur une source), INSTRUMENTAL.
        - STEMS+FX : 8 pads réglables (clic droit) : un effet sur une source, ou une fonction STEMS.
        - SAMPLER : la banque choisie pour ce deck ; départ immédiat ; synchro Deck A, Deck B ou Master.
        Chaque pad a un voyant au-dessus. Les pads partent à l'appui (pas au relâchement).
        Mode DÉPLACER : on glisse un pad sur un autre pour les échanger, sans les déclencher ;
        la disposition est gardée par onglet et par deck, et « ↺ » remet celle d'origine. */
    class PerformancePanel final : public juce::Component,
                                   public juce::FileDragAndDropTarget,
                                   public juce::DragAndDropTarget,
                                   private juce::Timer
    {
    public:
        enum Tab { hotCues = 0, stems, stemsFx, sampler, numTabs };
        enum StemFunction { vocal = 0, melody, bass, acapella, kick, hihat, fx, instrumental };
        static constexpr int numPads = 8;

        PerformancePanel (AppServices& services, SampleLibrary& samples, int deck, juce::Colour accent);
        ~PerformancePanel() override;

        /** Appui (pressed) ou relâchement d'une fonction d'un onglet (numéro d'origine, 0 à 7), même
            si l'onglet n'est pas affiché : raccourcis clavier. */
        void press (Tab tab, int function, bool pressed = true);
        void setTab (Tab newTab);
        /** État d'une fonction (voyants des contrôleurs MIDI). */
        bool isOn (Tab tab, int function) const;
        static juce::String getTabName (int tab);
        static juce::String getStemFunctionName (int function);

        void paint (juce::Graphics&) override;
        void resized() override;

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;
        void fileDragMove (const juce::StringArray&, int x, int y) override;
        void fileDragExit (const juce::StringArray&) override;
        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragMove (const SourceDetails&) override;
        void itemDragExit (const SourceDetails&) override;
        void itemDropped (const SourceDetails&) override;

    private:
        class Pad;
        friend class Pad;

        /** Pad STEMS+FX : kind 0 = effet (effect, source, beats), 1 = fonction STEMS (stemFunction). */
        struct FxPad
        {
            int kind = 0, effect = 0, source = 1, stemFunction = 0;
            float beats = 0.5f;
        };

        struct PadLook
        {
            juce::String label, sub;
            juce::Colour colour;
            bool lit = false, led = false, enabled = true;
        };

        void timerCallback() override;
        PadLook lookFor (int function) const;
        void padDown (int position, const juce::MouseEvent& e);
        void padUp (int position);
        void showPadMenu (int position);
        void swapPads (int a, int b);
        void resetLayout();
        int padAt (juce::Point<int> pointInPanel) const;
        void loadState();
        void saveState();

        void hotCue (int index, bool pressed, bool erase);
        void stemFunction (int function);
        bool isStemFunctionOn (int function) const;
        void toggleFxPad (int index);
        void toggleStemFx();
        void startEffect (int slot, const FxPad& config);
        bool requestStemsIfNeeded();
        void importToPad (int pad, const juce::File& file);
        void showBankMenu();
        void showSyncMenu();

        AppServices& services;
        SampleLibrary& samples;
        const int deck;
        const juce::Colour accent;
        DeckControls& controls;

        Tab tab = hotCues;
        std::array<std::array<int, numPads>, numTabs> order {};
        std::array<std::unique_ptr<Pad>, numPads> pads;
        std::array<juce::TextButton, numTabs> tabButtons;
        juce::TextButton arrangeButton, resetButton, bankButton, syncButton;
        bool arranging = false;
        int dragFrom = -1, dragOver = -1, dropTarget = -1;

        std::array<FxPad, numPads> fxPads;
        std::array<int, numPads> fxPadSlot {};   // emplacement d'effet du moteur (1 à 3) ou -1
        FxPad stemFx;                            // pad FX de l'onglet STEMS (emplacement 0)
        DeckPlaybackState playback;
        juce::String statusText;
        juce::Rectangle<int> statusArea;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PerformancePanel)
    };
}
