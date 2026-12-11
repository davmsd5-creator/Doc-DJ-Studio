// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace docdj
{
    class SampleLibrary;

    /** BANQUE DE SAMPLES (en bas à droite) : choisir, créer, renommer et supprimer des banques ;
        pour chacun des 8 pads : importer (bouton ou glisser-déposer d'un fichier du Mac ou de la
        bibliothèque), remplacer, renommer, couleur, volume, tempo (pour la synchro) et supprimer. */
    class SampleBankPanel final : public juce::Component,
                                  public juce::FileDragAndDropTarget,
                                  public juce::DragAndDropTarget
    {
    public:
        explicit SampleBankPanel (SampleLibrary& samples);
        ~SampleBankPanel() override;

        void paint (juce::Graphics&) override;
        void resized() override;

        bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
        void filesDropped (const juce::StringArray& files, int x, int y) override;
        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDropped (const SourceDetails&) override;

    private:
        struct Row
        {
            juce::TextButton colour, menu, play;
            juce::Label name, bpm;
            juce::Slider volume;
        };

        void refresh();
        void importFiles (const juce::StringArray& files, int firstPad);
        void chooseFiles (int firstPad);
        void showRowMenu (int pad);
        void showColourMenu (int pad);
        int rowAt (int y) const;

        SampleLibrary& samples;
        int bank = 0;
        juce::ComboBox bankBox;
        juce::TextButton addBank, renameBank, removeBank, importButton;
        std::array<Row, 8> rows;
        juce::String message;
        juce::Rectangle<int> messageArea;
        std::unique_ptr<juce::FileChooser> chooser;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleBankPanel)
    };
}
