// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/SampleBankPanel.h"

#include "Core/Text.h"
#include "EffectsEngine/SampleLibrary.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    namespace
    {
        const juce::Colour palette[] = { juce::Colour (0xffff4d4d), juce::Colour (0xffff9b3d), juce::Colour (0xffffd93d),
                                         juce::Colour (0xff4cd964), juce::Colour (0xff3dd6ff), juce::Colour (0xff4d7cff),
                                         juce::Colour (0xffa45cff), juce::Colour (0xffff5cc8), juce::Colour (0xffe9ebef) };
        const char* paletteNames[] = { "Rouge", "Orange", "Jaune", "Vert", "Cyan", "Bleu", "Violet", "Rose", "Blanc" };
        const char* audioPattern = "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg;*.m4a";
    }

    SampleBankPanel::SampleBankPanel (SampleLibrary& sampleLibrary) : samples (sampleLibrary)
    {
        bank = samples.getDeckBank (0);
        bankBox.onChange = [this]
        {
            if (bankBox.getSelectedItemIndex() >= 0)
            {
                bank = bankBox.getSelectedItemIndex();
                refresh();
            }
        };
        bankBox.setTooltip (fr ("Banque affichée ici (chaque deck choisit la sienne dans son onglet SAMPLER)"));
        addAndMakeVisible (bankBox);

        auto setUp = [this] (juce::TextButton& b, const juce::String& text, const juce::String& tip, std::function<void()> click)
        {
            b.setButtonText (text);
            b.setTooltip (tip);
            ui::styleButton (b, theme::accent, 11.0f);
            b.onClick = std::move (click);
            addAndMakeVisible (b);
        };
        setUp (addBank, "+", fr ("Nouvelle banque"), [this]
        {
            bank = samples.addBank ({});
            refresh();
        });
        setUp (renameBank, juce::String::fromUTF8 ("✎"), fr ("Renommer la banque"), [this]
        {
            auto* window = new juce::AlertWindow (fr ("Renommer la banque"), {}, juce::MessageBoxIconType::NoIcon, this);
            window->addTextEditor ("name", samples.getBank (bank).name);
            window->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            window->addButton (fr ("Annuler"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result)
            {
                if (result == 1)
                    samples.renameBank (bank, window->getTextEditorContents ("name"));
            }), true);
        });
        setUp (removeBank, juce::String::fromUTF8 ("✕"), fr ("Supprimer la banque (les fichiers restent dans le dossier Samples)"), [this]
        {
            if (samples.getNumBanks() <= 1)
            {
                message = fr ("Il faut garder au moins une banque.");
                repaint();
                return;
            }
            const auto index = bank;
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, fr ("Supprimer la banque"),
                                                fr ("Supprimer « ") + samples.getBank (index).name + fr (" » ?"), fr ("Supprimer"),
                                                fr ("Annuler"), this, juce::ModalCallbackFunction::create ([this, index] (int result)
            {
                if (result == 1)
                {
                    samples.removeBank (index);
                    bank = juce::jmin (bank, samples.getNumBanks() - 1);
                    refresh();
                }
            }));
        });
        setUp (importButton, fr ("IMPORTER…"), fr ("Importer des sons du Mac dans les pads vides de la banque"),
               [this] { chooseFiles (-1); });

        for (int pad = 0; pad < (int) rows.size(); ++pad)
        {
            auto& row = rows[(size_t) pad];
            row.colour.setTooltip (fr ("Couleur du pad"));
            row.colour.onClick = [this, pad] { showColourMenu (pad); };
            addAndMakeVisible (row.colour);

            row.name.setEditable (false, true, false);
            row.name.setTooltip (fr ("Double-clic : renommer"));
            row.name.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            row.name.setColour (juce::Label::textColourId, theme::textPrimary);
            row.name.onTextChange = [this, pad] { samples.renameSlot (bank, pad, rows[(size_t) pad].name.getText()); };
            addAndMakeVisible (row.name);

            row.volume.setSliderStyle (juce::Slider::LinearHorizontal);
            row.volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            row.volume.setRange (0.0, 1.0);
            row.volume.setDoubleClickReturnValue (true, 1.0);
            row.volume.setColour (juce::Slider::trackColourId, theme::accent);
            row.volume.setTooltip (fr ("Volume du pad (double-clic : 100 %)"));
            row.volume.onValueChange = [this, pad] { samples.setSlotVolume (bank, pad, (float) rows[(size_t) pad].volume.getValue()); };
            addAndMakeVisible (row.volume);

            row.bpm.setEditable (false, true, false);
            row.bpm.setJustificationType (juce::Justification::centred);
            row.bpm.setFont (juce::FontOptions (11.0f));
            row.bpm.setColour (juce::Label::textColourId, theme::textSecondary);
            row.bpm.setTooltip (fr ("Tempo du son (pour la synchro). Double-clic : saisir ; 0 = son sans tempo"));
            row.bpm.onTextChange = [this, pad]
            {
                samples.setSlotBpm (bank, pad, rows[(size_t) pad].bpm.getText().replaceCharacter (',', '.').getDoubleValue());
            };
            addAndMakeVisible (row.bpm);

            setUp (row.play, juce::String::fromUTF8 ("▶"), fr ("Écouter (sur le deck qui joue cette banque)"), [this, pad]
            {
                for (int d = 0; d < SampleLibrary::numDecks; ++d)
                    if (samples.getDeckBank (d) == bank)
                    {
                        samples.trigger (d, pad);
                        return;
                    }
                message = fr ("Choisissez cette banque sur un deck (onglet SAMPLER) pour l'écouter.");
                repaint();
            });
            setUp (row.menu, juce::String::fromUTF8 ("…"), fr ("Importer, remplacer, son de départ, supprimer"), [this, pad] { showRowMenu (pad); });
        }

        samples.onChange = [safe = juce::Component::SafePointer<SampleBankPanel> (this)]
        {
            if (safe != nullptr)
                safe->refresh();
        };
        refresh();
    }

    SampleBankPanel::~SampleBankPanel()
    {
        samples.onChange = nullptr;
    }

    void SampleBankPanel::refresh()
    {
        bank = juce::jlimit (0, samples.getNumBanks() - 1, bank);
        bankBox.clear (juce::dontSendNotification);
        for (int b = 0; b < samples.getNumBanks(); ++b)
        {
            juce::String used;
            for (int d = 0; d < SampleLibrary::numDecks; ++d)
                if (samples.getDeckBank (d) == b)
                    used << (used.isEmpty() ? "  (" : " ") << (d == 0 ? "A" : "B");
            bankBox.addItem (samples.getBank (b).name + (used.isNotEmpty() ? used + ")" : juce::String()), b + 1);
        }
        bankBox.setSelectedItemIndex (bank, juce::dontSendNotification);

        const auto& current = samples.getBank (bank);
        for (int pad = 0; pad < (int) rows.size(); ++pad)
        {
            const auto& slot = current.slots[(size_t) pad];
            auto& row = rows[(size_t) pad];
            row.colour.setColour (juce::TextButton::buttonColourId, slot.colour);
            row.colour.setButtonText (juce::String (pad + 1));
            row.colour.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
            const bool missing = ! slot.isEmpty() && ! slot.source.startsWith ("builtin:") && ! juce::File (slot.source).existsAsFile();
            row.name.setText (slot.isEmpty() ? fr ("— vide —") : slot.name + (missing ? fr (" (fichier absent)") : juce::String()),
                              juce::dontSendNotification);
            row.name.setEditable (false, ! slot.isEmpty(), false);
            row.name.setColour (juce::Label::textColourId, slot.isEmpty() ? theme::textSecondary : (missing ? theme::error : theme::textPrimary));
            row.volume.setValue (slot.volume, juce::dontSendNotification);
            row.volume.setEnabled (! slot.isEmpty());
            row.bpm.setText (slot.bpm > 0.0 ? juce::String (slot.bpm, 1) : (slot.isEmpty() ? juce::String() : juce::String ("-- BPM")),
                             juce::dontSendNotification);
            row.bpm.setEditable (false, ! slot.isEmpty(), false);
            row.play.setEnabled (! slot.isEmpty());
        }
        repaint();
    }

    void SampleBankPanel::paint (juce::Graphics& g)
    {
        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (message.isNotEmpty() ? message : fr ("Glissez des sons du Mac ou de la bibliothèque sur une ligne ou sur un pad SAMPLER"),
                    messageArea, juce::Justification::centredLeft, true);
    }

    void SampleBankPanel::resized()
    {
        auto area = getLocalBounds();
        auto top = area.removeFromTop (24);
        importButton.setBounds (top.removeFromRight (78).reduced (1, 1));
        removeBank.setBounds (top.removeFromRight (26).reduced (1, 1));
        renameBank.setBounds (top.removeFromRight (26).reduced (1, 1));
        addBank.setBounds (top.removeFromRight (26).reduced (1, 1));
        bankBox.setBounds (top.reduced (1, 1));
        messageArea = area.removeFromBottom (16);
        area.removeFromTop (2);

        const auto rowHeight = juce::jmin (28, area.getHeight() / (int) rows.size());
        for (auto& row : rows)
        {
            auto r = area.removeFromTop (rowHeight).reduced (0, 1);
            row.colour.setBounds (r.removeFromLeft (24));
            r.removeFromLeft (4);
            row.menu.setBounds (r.removeFromRight (24));
            row.play.setBounds (r.removeFromRight (26));
            row.bpm.setBounds (r.removeFromRight (52));
            row.volume.setBounds (r.removeFromRight (juce::jmax (50, r.getWidth() / 3)));
            row.name.setBounds (r);
        }
    }

    int SampleBankPanel::rowAt (int y) const
    {
        for (int pad = 0; pad < (int) rows.size(); ++pad)
        {
            const auto b = rows[(size_t) pad].name.getBounds();
            if (y >= b.getY() - 1 && y < b.getBottom() + 1)
                return pad;
        }
        return -1;
    }

    void SampleBankPanel::importFiles (const juce::StringArray& files, int firstPad)
    {
        // firstPad < 0 : dans les pads vides, dans l'ordre.
        int pad = firstPad;
        int imported = 0;
        juce::String error;
        for (const auto& path : files)
        {
            if (firstPad < 0)
            {
                pad = -1;
                for (int p = 0; p < SampleLibrary::padsPerBank && pad < 0; ++p)
                    if (samples.getBank (bank).slots[(size_t) p].isEmpty())
                        pad = p;
                if (pad < 0)
                {
                    error = fr ("Banque pleine : créez une nouvelle banque (+).");
                    break;
                }
            }
            if (pad >= SampleLibrary::padsPerBank)
                break;
            if (samples.importFile (bank, pad, juce::File (path), error))
                ++imported;
            if (firstPad >= 0)
                ++pad;
        }
        message = error.isNotEmpty() ? error : juce::String (imported) + fr (" son(s) importé(s)");
        refresh();
    }

    void SampleBankPanel::chooseFiles (int firstPad)
    {
        chooser = std::make_unique<juce::FileChooser> (fr ("Importer des sons"), juce::File(), audioPattern);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | (firstPad < 0 ? juce::FileBrowserComponent::canSelectMultipleItems : 0),
                              [this, firstPad] (const juce::FileChooser& fc)
        {
            juce::StringArray files;
            for (const auto& f : fc.getResults())
                files.add (f.getFullPathName());
            if (! files.isEmpty())
                importFiles (files, firstPad);
        });
    }

    void SampleBankPanel::showRowMenu (int pad)
    {
        const auto& slot = samples.getBank (bank).slots[(size_t) pad];
        juce::PopupMenu menu;
        menu.addItem (slot.isEmpty() ? fr ("Importer un son…") : fr ("Remplacer le son…"), [this, pad] { chooseFiles (pad); });
        juce::PopupMenu builtIns;
        const auto names = SampleLibrary::getBuiltInNames();
        for (int i = 0; i < names.size(); ++i)
            builtIns.addItem (names[i], [this, pad, i] { samples.setBuiltIn (bank, pad, i); });
        menu.addSubMenu (fr ("Son de départ"), builtIns);
        menu.addItem (fr ("Renommer…"), ! slot.isEmpty(), false, [this, pad] { rows[(size_t) pad].name.showEditor(); });
        menu.addItem (fr ("Tempo (BPM)…"), ! slot.isEmpty(), false, [this, pad] { rows[(size_t) pad].bpm.showEditor(); });
        menu.addSeparator();
        menu.addItem (fr ("Supprimer le son"), ! slot.isEmpty(), false, [this, pad] { samples.clearSlot (bank, pad); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rows[(size_t) pad].menu));
    }

    void SampleBankPanel::showColourMenu (int pad)
    {
        juce::PopupMenu menu;
        for (int i = 0; i < (int) std::size (palette); ++i)
            menu.addColouredItem (i + 1, fr (paletteNames[i]), palette[i], true, samples.getBank (bank).slots[(size_t) pad].colour == palette[i]);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rows[(size_t) pad].colour), [this, pad] (int choice)
        {
            if (choice > 0)
                samples.setSlotColour (bank, pad, palette[choice - 1]);
        });
    }

    void SampleBankPanel::filesDropped (const juce::StringArray& files, int, int y)
    {
        importFiles (files, rowAt (y));
    }

    bool SampleBankPanel::isInterestedInDragSource (const SourceDetails& details)
    {
        return details.description.toString().startsWith ("track:");
    }

    void SampleBankPanel::itemDropped (const SourceDetails& details)
    {
        importFiles ({ details.description.toString().fromFirstOccurrenceOf ("track:", false, false) }, rowAt (details.localPosition.y));
    }
}
