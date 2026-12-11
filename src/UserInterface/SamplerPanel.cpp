// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/SamplerPanel.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include "AudioEngine/AudioEngine.h"
#include "Core/Text.h"
#include "Settings/AppSettings.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    SamplerPanel::SamplerPanel (AppServices& appServices) : services (appServices)
    {
        for (size_t i = 0; i < pads.size(); ++i)
        {
            auto& pad = pads[i];
            ui::styleButton (pad, ui::hotCueColours[(i + 4) % 8], 11.0f);
            pad.setTooltip (fr ("Clic : jouer • clic droit : charger un son, son de départ, vider • glisser un fichier ici"));
            pad.setTriggeredOnMouseDown (true);
            pad.onClick = [this, i]
            {
                if (juce::ModifierKeys::currentModifiers.isPopupMenu())
                    showMenu ((int) i);
                else
                    services.engine->triggerSample ((int) i, true);
            };
            addAndMakeVisible (pad);

            const auto saved = services.settings != nullptr ? services.settings->getString ("sampler.slot" + juce::String ((int) i), "builtin")
                                                            : juce::String ("builtin");
            loadSlot ((int) i, saved == "builtin" ? "builtin:" + juce::String ((int) i) : saved, false);
        }

        volume.setSliderStyle (juce::Slider::LinearVertical);
        volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        volume.setRange (0.0, 1.0);
        volume.setValue (services.engine->getSamplerParameters().volume.load(), juce::dontSendNotification);
        volume.setColour (juce::Slider::trackColourId, theme::accent);
        volume.setTooltip (fr ("Volume du sampler (va au Master)"));
        volume.onValueChange = [this] { services.engine->getSamplerParameters().volume = (float) volume.getValue(); };
        addAndMakeVisible (volume);
        startTimerHz (20);
    }

    void SamplerPanel::loadSlot (int slot, const juce::String& source, bool save)
    {
        std::shared_ptr<const SampleSound> sound;
        if (source.startsWith ("builtin:"))
            sound = makeBuiltInSample (source.fromFirstOccurrenceOf ("builtin:", false, false).getIntValue());
        else if (source.isNotEmpty())
        {
            juce::AudioFormatManager formats;
            formats.registerBasicFormats();
            const juce::File file (source);
            if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file)); reader != nullptr)
            {
                auto s = std::make_shared<SampleSound>();
                const auto length = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (30.0 * reader->sampleRate));
                s->audio.setSize (2, length);
                reader->read (&s->audio, 0, length, 0, true, true);
                s->sampleRate = reader->sampleRate;
                s->name = file.getFileNameWithoutExtension().substring (0, 12).toUpperCase();
                sound = std::move (s);
            }
        }
        services.engine->setSample (slot, sound);
        pads[(size_t) slot].setButtonText (sound != nullptr ? sound->name : fr ("vide"));
        if (save && services.settings != nullptr)
        {
            services.settings->setString ("sampler.slot" + juce::String (slot), source.isEmpty() ? juce::String ("none") : source);
            services.settings->save();
        }
    }

    void SamplerPanel::showMenu (int slot)
    {
        juce::PopupMenu menu, builtIn;
        menu.addItem (1, fr ("Charger un son…"));
        for (int i = 0; i < 8; ++i)
            builtIn.addItem (100 + i, makeBuiltInSample (i, 8000.0)->name);
        menu.addSubMenu (fr ("Son de départ"), builtIn);
        menu.addItem (2, fr ("Vider"));
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (pads[(size_t) slot]), [this, slot] (int choice)
        {
            if (choice == 2)
                loadSlot (slot, {}, true);
            else if (choice >= 100)
                loadSlot (slot, "builtin:" + juce::String (choice - 100), true);
            else if (choice == 1)
            {
                chooser = std::make_unique<juce::FileChooser> (fr ("Son pour le pad ") + juce::String (slot + 1),
                                                               juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                               "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                      [this, slot] (const juce::FileChooser& c)
                                      {
                                          if (c.getResult().existsAsFile())
                                              loadSlot (slot, c.getResult().getFullPathName(), true);
                                      });
            }
        });
    }

    void SamplerPanel::filesDropped (const juce::StringArray& files, int x, int y)
    {
        for (size_t i = 0; i < pads.size(); ++i)
            if (pads[i].getBounds().contains (x, y) && ! files.isEmpty())
                loadSlot ((int) i, files[0], true);
    }

    void SamplerPanel::timerCallback()
    {
        for (size_t i = 0; i < pads.size(); ++i)
            pads[i].setToggleState (services.engine->isSamplePlaying ((int) i), juce::dontSendNotification);
    }

    void SamplerPanel::paint (juce::Graphics& g)
    {
        ui::paintPanel (g, getLocalBounds(), theme::neutral, fr ("SAMPLER"));
    }

    void SamplerPanel::resized()
    {
        auto area = ui::panelContent (getLocalBounds(), true);
        volume.setBounds (area.removeFromRight (24));
        area.removeFromRight (4);
        const auto w = area.getWidth() / 4, h = area.getHeight() / 2;
        for (size_t i = 0; i < pads.size(); ++i)
            pads[i].setBounds (juce::Rectangle<int> (area.getX() + (int) (i % 4) * w, area.getY() + (int) (i / 4) * h, w, h).reduced (2));
    }
}
