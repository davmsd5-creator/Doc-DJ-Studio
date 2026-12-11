// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/StemsPanel.h"

#include "AudioEngine/AudioEngine.h"
#include "Core/Text.h"
#include "DeckManager/DeckManager.h"
#include "Settings/AppSettings.h"
#include "StemsEngine/StemsService.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    namespace
    {
        const char* const stemShortNames[] = { "VOC", "MEL", "BASS", "DRUM" };
        const juce::Colour stemColours[] = { juce::Colour (0xffff5cc8), juce::Colour (0xffffd93d),
                                             juce::Colour (0xff4cd964), juce::Colour (0xff3dd6ff) };
    }

    StemsPanel::StemsPanel (AppServices& appServices) : services (appServices)
    {
        for (int d = 0; d < 2; ++d)
        {
            auto& s = strips[(size_t) d];
            s.deck = d;
            auto& controls = services.engine->getDeckControls (d);
            const auto accent = d == 0 ? theme::deckA : theme::deckB;

            s.prepare.setButtonText (fr ("PRÉPARER"));
            s.prepare.setTooltip (fr ("Sépare le morceau du deck en 4 stems (quelques minutes, en arrière-plan). "
                                      "Le morceau continue de jouer normalement."));
            ui::styleButton (s.prepare, accent);
            s.prepare.onClick = [this, &s] { prepareOrCancel (s); };
            addAndMakeVisible (s.prepare);

            for (size_t i = 0; i < 4; ++i)
            {
                auto& level = s.levels[i];
                level.setSliderStyle (juce::Slider::LinearVertical);
                level.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
                level.setRange (0.0, 1.0);
                level.setValue (1.0, juce::dontSendNotification);
                level.setDoubleClickReturnValue (true, 1.0);
                level.setColour (juce::Slider::trackColourId, stemColours[i]);
                level.setTooltip (juce::String (StemSet::getName ((int) i)) + fr (" : niveau (double-clic = 100 %)"));
                level.onValueChange = [&controls, &level, i] { controls.stemLevel[i] = (float) level.getValue(); };
                addAndMakeVisible (level);

                auto& mute = s.mutes[i];
                mute.setButtonText ("M");
                mute.setTooltip (fr ("Couper ce stem"));
                ui::styleButton (mute, theme::error);
                mute.onClick = [&controls, i] { controls.stemMute[i] = ! controls.stemMute[i].load(); };
                addAndMakeVisible (mute);

                auto& solo = s.solos[i];
                solo.setButtonText ("S");
                solo.setTooltip (fr ("N'écouter que ce stem (plusieurs possibles)"));
                ui::styleButton (solo, stemColours[i]);
                solo.onClick = [&controls, i] { controls.stemSolo[i] = ! controls.stemSolo[i].load(); };
                addAndMakeVisible (solo);
            }
        }

        clearCache.setButtonText (fr ("Vider"));
        clearCache.setTooltip (fr ("Efface les stems déjà préparés (ils seront refaits au besoin)"));
        ui::styleButton (clearCache, theme::accent);
        clearCache.onClick = [this]
        {
            if (services.stems != nullptr)
                services.stems->clearCache();
            cacheText.clear();
        };
        addAndMakeVisible (clearCache);

        ui::styleButton (qualityButton, juce::Colour (0xffa45cff), 10.5f);
        qualityButton.setTooltip (fr ("Qualité de séparation. MAXIMALE : voix par BS-RoFormer (le moins de fuites "
                                      "d'instruments, plusieurs minutes par morceau). RAPIDE : modèles MDX-Net (≈ 1 minute)."));
        qualityButton.onClick = [this]
        {
            if (services.stems == nullptr)
                return;
            const auto maximum = ! services.stems->isMaximumQuality();
            services.stems->setMaximumQuality (maximum);
            if (services.settings != nullptr)
            {
                services.settings->setString ("stems.quality", maximum ? "max" : "fast");
                services.settings->save();
            }
            updateQualityButton();
        };
        addAndMakeVisible (qualityButton);
        updateQualityButton();
        startTimerHz (10);
    }

    StemsPanel::~StemsPanel() = default;

    void StemsPanel::updateQualityButton()
    {
        const bool maximum = services.stems != nullptr && services.stems->isMaximumQuality();
        qualityButton.setButtonText (maximum ? fr ("QUALITÉ MAXIMALE") : fr ("QUALITÉ RAPIDE"));
        qualityButton.setToggleState (maximum, juce::dontSendNotification);
    }

    void StemsPanel::prepareOrCancel (Strip& s)
    {
        if (services.stems == nullptr)
            return;
        const auto status = services.stems->getStatus (s.deck);
        if (status.state == StemsService::State::waiting || status.state == StemsService::State::separating
            || status.state == StemsService::State::downloading || status.state == StemsService::State::loading)
        {
            services.stems->cancel (s.deck);
            return;
        }
        const auto track = services.decks->getDeck (s.deck).getTrack();
        if (track == nullptr)
        {
            s.status = fr ("Chargez d'abord un morceau.");
            repaint();
            return;
        }
        services.stems->request (s.deck, track, true);
    }

    void StemsPanel::timerCallback()
    {
        for (auto& s : strips)
        {
            auto& controls = services.engine->getDeckControls (s.deck);
            const auto state = services.engine->getDeckState (s.deck);
            bool anySolo = false;
            for (size_t i = 0; i < 4; ++i)
                anySolo = anySolo || controls.stemSolo[i].load();
            for (size_t i = 0; i < 4; ++i)
            {
                s.mutes[i].setToggleState (controls.stemMute[i].load(), juce::dontSendNotification);
                s.solos[i].setToggleState (controls.stemSolo[i].load(), juce::dontSendNotification);
                if (! s.levels[i].isMouseButtonDown())
                    s.levels[i].setValue (controls.stemLevel[i].load(), juce::dontSendNotification);
                s.levels[i].setAlpha (state.stemsActive && ! controls.stemMute[i].load() && (! anySolo || controls.stemSolo[i].load()) ? 1.0f : 0.45f);
            }

            juce::String text;
            float progress = 0.0f;
            bool working = false;
            if (services.stems == nullptr)
                text = fr ("Stems indisponibles");
            else
            {
                const auto status = services.stems->getStatus (s.deck);
                working = status.state == StemsService::State::waiting || status.state == StemsService::State::loading
                          || status.state == StemsService::State::downloading || status.state == StemsService::State::separating;
                progress = status.progress;
                if (state.stemsActive)
                    text = fr ("Stems prêts");
                else if (! state.hasTrack)
                    text = fr ("Pas de morceau");
                else if (status.message.isNotEmpty())
                    text = status.message;
                else
                    text = fr ("Stems pas encore préparés");
            }
            s.prepare.setButtonText (working ? fr ("ANNULER") : fr ("PRÉPARER"));
            s.prepare.setEnabled (services.stems != nullptr && (working || (state.hasTrack && ! state.stemsActive)));
            if (text != s.status || std::abs (progress - s.progress) > 0.001f)
            {
                s.status = text;
                s.progress = working ? progress : 0.0f;
                repaint (s.header);
            }
        }

        if (services.stems != nullptr && ++ticks % 50 == 1)
        {
            const auto bytes = services.stems->getCacheBytes();
            cacheText = fr ("Cache des stems : ") + juce::File::descriptionOfSizeInBytes (bytes)
                        + (services.stems->areModelsInstalled() ? juce::String() : fr (" · modèles à télécharger (≈ 90 Mo)"));
            repaint (footer);
        }
    }

    void StemsPanel::paint (juce::Graphics& g)
    {
        ui::paintPanel (g, getLocalBounds(), theme::neutral, fr ("STEMS MIXER"));
        for (auto& s : strips)
        {
            auto header = s.header;
            g.setColour (s.deck == 0 ? theme::deckA : theme::deckB);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (s.deck == 0 ? "A" : "B", header.removeFromLeft (14), juce::Justification::centredLeft, false);
            if (s.progress > 0.0f)
            {
                g.setColour (theme::accent.withAlpha (0.25f));
                g.fillRect (header.withWidth ((int) (header.getWidth() * s.progress)));
            }
            g.setColour (theme::textSecondary);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (s.status, header.reduced (2, 0), juce::Justification::centredLeft, true);

            for (size_t i = 0; i < 4; ++i)
            {
                const auto r = s.levels[i].getBounds();
                g.setColour (stemColours[i]);
                g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
                g.drawText (stemShortNames[i], r.withY (r.getY() - 13).withHeight (12), juce::Justification::centred, false);
            }
        }
        g.setColour (theme::textSecondary.withAlpha (0.8f));
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (cacheText, footer, juce::Justification::centredLeft, true);
    }

    void StemsPanel::resized()
    {
        auto area = ui::panelContent (getLocalBounds(), true);
        footer = area.removeFromBottom (18);
        clearCache.setBounds (footer.removeFromRight (54).reduced (0, 1));
        qualityButton.setBounds (footer.removeFromRight (124).reduced (2, 1));

        const auto half = area.getHeight() / 2;
        for (auto& s : strips)
        {
            auto part = area.removeFromTop (half).reduced (0, 2);
            auto top = part.removeFromTop (20);
            s.prepare.setBounds (top.removeFromRight (84).reduced (0, 1));
            s.header = top;
            part.removeFromTop (14);   // noms des stems
            auto buttons = part.removeFromBottom (20);
            const auto w = part.getWidth() / 4;
            const bool flat = part.getHeight() < 44;   // peu de hauteur : niveaux à l'horizontale
            for (size_t i = 0; i < 4; ++i)
            {
                s.levels[i].setSliderStyle (flat ? juce::Slider::LinearHorizontal : juce::Slider::LinearVertical);
                s.levels[i].setBounds (flat ? part.removeFromLeft (w).reduced (4, 0) : part.removeFromLeft (w).reduced (w / 4, 0));
                auto cell = buttons.removeFromLeft (w).reduced (2, 0);
                s.mutes[i].setBounds (cell.removeFromLeft (cell.getWidth() / 2).reduced (1, 0));
                s.solos[i].setBounds (cell.reduced (1, 0));
            }
        }
    }
}
