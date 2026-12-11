// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/DeckComponent.h"

#include "BPMEngine/BpmMath.h"
#include "Core/Text.h"
#include "DeckManager/TrackDecoder.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    namespace
    {
        const char* const loopSizes[] = { "1/8", "1/4", "1/2", "1", "2", "4", "8", "16", "32" };

        juce::String beatsLabel (double beats)
        {
            for (int i = 0; i < 9; ++i)
                if (std::abs (std::pow (2.0, i - 3) - beats) < 1.0e-6)
                    return loopSizes[i];
            return juce::String (beats);
        }
    }

    DeckComponent::DeckComponent (Deck& deckToShow, DeckManager& deckManager, AudioEngine& audioEngine, juce::Colour accentColour)
        : deck (deckToShow),
          manager (deckManager),
          engine (audioEngine),
          controls (audioEngine.getDeckControls (deckToShow.getIndex())),
          accent (accentColour),
          supportedFormats (describeSupportedFormats (deckManager.getFormats())),
          jog (audioEngine, deckToShow.getIndex(), accentColour),
          overview (audioEngine, deckToShow.getIndex(), accentColour),
          cueButton (TransportButton::Kind::cue, accentColour),
          playButton (TransportButton::Kind::playPause, accentColour)
    {
        setTitle (deck.getName());
        const auto d = deck.getIndex();

        auto setUp = [this] (juce::TextButton& b, const juce::String& text, const juce::String& tip, juce::Colour on,
                             std::function<void()> click)
        {
            b.setButtonText (text);
            b.setTooltip (tip);
            ui::styleButton (b, on);
            b.onClick = std::move (click);
            addAndMakeVisible (b);
        };

        setUp (loadButton, fr ("Charger…"), fr ("Choisir un morceau (ou le glisser ici depuis un dossier ou la bibliothèque)"),
               accent, [this] { chooseFile(); });
        setUp (ejectButton, fr ("Éjecter"), fr ("Retirer le morceau du deck"), accent, [this]
        {
            if (! refuseIfPlaying())
                deck.eject();
        });

        addAndMakeVisible (jog);
        addAndMakeVisible (overview);

        pitchFader.setSliderStyle (juce::Slider::LinearVertical);
        pitchFader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        pitchFader.setRange (-1.0, 1.0);
        pitchFader.setValue (0.0, juce::dontSendNotification);
        pitchFader.setDoubleClickReturnValue (true, 0.0);
        pitchFader.setColour (juce::Slider::trackColourId, accent);
        pitchFader.getProperties().set ("bipolar", true);
        pitchFader.setTooltip (fr ("Pitch : vers le bas = plus rapide (comme sur une platine). Double-clic : 0 %"));
        pitchFader.onValueChange = [this] { controls.pitch = (float) -pitchFader.getValue(); };
        addAndMakeVisible (pitchFader);

        setUp (rangeButton, juce::String::fromUTF8 ("±8 %"), fr ("Plage du pitch"), accent, [this]
        {
            rangeIndex = (rangeIndex + 1) % (int) bpm::pitchRanges.size();
            const auto range = bpm::pitchRanges[(size_t) rangeIndex];
            controls.pitchRange = (float) range;
            rangeButton.setButtonText (juce::String::fromUTF8 ("±") + juce::String ((int) range) + " %");
        });
        setUp (syncButton, "SYNC", fr ("SYNC : prend le tempo et la phase de l'horloge Master"), juce::Colour (0xff38e08c),
               [this] { controls.sync = ! controls.sync.load(); });
        setUp (masterButton, "MASTER", fr ("Ce deck devient l'horloge Master (les autres decks en SYNC le suivent)"),
               juce::Colour (0xffffd93d), [this, d]
        {
            engine.getClockParameters().source = (int) (d == 0 ? ClockSource::deckA : ClockSource::deckB);
        });
        setUp (keyLockButton, "KEY", fr ("Key Lock : le tempo change sans changer la tonalité"), accent,
               [this] { controls.keyLock = ! controls.keyLock.load(); });
        setUp (quantizeButton, "Q", fr ("Quantize : hot cues et boucles calés sur les temps"), accent,
               [this] { controls.quantize = ! controls.quantize.load(); });
        setUp (bpmButton, "BPM", fr ("BPM du morceau : saisie, ×2, ×½, grille"), accent, [this] { showBpmMenu(); });

        bpmEdit.setEditable (true, true, false);
        bpmEdit.setJustificationType (juce::Justification::centred);
        bpmEdit.setFont (juce::FontOptions (24.0f, juce::Font::bold));
        bpmEdit.setColour (juce::Label::textColourId, theme::textPrimary);
        bpmEdit.setColour (juce::Label::backgroundColourId, theme::panelRaised);
        bpmEdit.setColour (juce::Label::outlineColourId, accent.withAlpha (0.55f));
        bpmEdit.setColour (juce::Label::backgroundWhenEditingColourId, juce::Colours::black);
        bpmEdit.setColour (juce::Label::textWhenEditingColourId, juce::Colours::white);
        bpmEdit.setTooltip (fr ("BPM actuel : cliquez, tapez un tempo (ex. 128) puis Entrée. "
                                "Sans BPM connu, la valeur devient le BPM du morceau."));
        bpmEdit.onEditorShow = [this]
        {
            if (auto* editor = bpmEdit.getCurrentTextEditor())
            {
                editor->setInputRestrictions (7, "0123456789.,");
                editor->setJustification (juce::Justification::centred);
                editor->selectAll();
            }
        };
        bpmEdit.onTextChange = [this] { applyTypedBpm (bpmEdit.getText()); };
        addAndMakeVisible (bpmEdit);

        setUp (jumpBackButton, juce::String::fromUTF8 ("◀"), fr ("Saut en arrière (taille de la boucle)"), accent,
               [this] { command (AudioCommand::Type::beatJump, -loopBeats); });
        setUp (jumpForwardButton, juce::String::fromUTF8 ("▶"), fr ("Saut en avant (taille de la boucle)"), accent,
               [this] { command (AudioCommand::Type::beatJump, loopBeats); });
        setUp (halveButton, juce::String::fromUTF8 ("½"), fr ("Boucle deux fois plus courte"), accent, [this]
        {
            loopBeats = juce::jmax (0.125, loopBeats * 0.5);
            if (playback.looping)
                command (AudioCommand::Type::resizeLoop, 0.5);
        });
        setUp (doubleButton, juce::String::fromUTF8 ("×2"), fr ("Boucle deux fois plus longue"), accent, [this]
        {
            loopBeats = juce::jmin (32.0, loopBeats * 2.0);
            if (playback.looping)
                command (AudioCommand::Type::resizeLoop, 2.0);
        });
        setUp (loopButton, "LOOP 4", fr ("Boucle automatique (en temps)"), ui::loopColour, [this]
        {
            command (playback.looping ? AudioCommand::Type::exitLoop : AudioCommand::Type::autoLoop, loopBeats);
        });
        setUp (loopInButton, "IN", fr ("Début de boucle"), ui::loopColour, [this] { command (AudioCommand::Type::loopIn); });
        setUp (loopOutButton, "OUT", fr ("Fin de boucle : la boucle démarre"), ui::loopColour, [this] { command (AudioCommand::Type::loopOut); });
        setUp (reloopButton, "RELOOP", fr ("Sortir de la boucle, ou la relancer"), ui::loopColour,
               [this] { command (AudioCommand::Type::exitLoop); });

        cueButton.setTooltip (fr ("CUE : en lecture, revient au point CUE ; à l'arrêt, pose le point CUE "
                                  "et fait écouter tant qu'on appuie"));
        cueButton.onPressChanged = [this] (bool pressed) { engine.deckCue (deck.getIndex(), pressed); };
        addAndMakeVisible (cueButton);

        playButton.setTooltip (fr ("Lecture / pause"));
        playButton.onPressChanged = [this] (bool pressed)
        {
            if (pressed)
                engine.deckPlayPause (deck.getIndex());
        };
        addAndMakeVisible (playButton);

        deck.addListener (this);
        updateControls();
        startTimerHz (30);
    }

    DeckComponent::~DeckComponent()
    {
        deck.removeListener (this);
    }

    void DeckComponent::command (AudioCommand::Type type, double value, std::uint64_t number)
    {
        engine.deckCommand (type, deck.getIndex(), value, 0.0, number);
    }

    void DeckComponent::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat().reduced ((float) theme::gap * 0.5f);
        g.setColour (isDragOver ? theme::panelRaised : theme::panel);
        g.fillRoundedRectangle (bounds, theme::cornerRadius);
        g.setColour (accent.withAlpha (isDragOver ? 1.0f : 0.6f));
        g.drawRoundedRectangle (bounds.reduced (0.75f), theme::cornerRadius, isDragOver ? 2.5f : 1.5f);

        // En-tête : nom du deck et titre
        auto header = headerArea;
        g.setColour (accent);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (deck.getName(), header.removeFromLeft (64), juce::Justification::centredLeft, false);

        g.setColour (theme::textPrimary);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        juce::String title, info;
        switch (deck.getState())
        {
            case Deck::State::empty:
                title = fr ("Glissez un morceau ici");
                info = supportedFormats;
                break;
            case Deck::State::loading:
                title = deck.getFile().getFileNameWithoutExtension();
                info = fr ("Chargement en mémoire… ") + juce::String (juce::roundToInt (deck.getLoadingProgress() * 100.0f)) + " %";
                break;
            case Deck::State::loaded:
                if (const auto track = deck.getTrack())
                {
                    title = track->info.artist.isNotEmpty() ? track->info.artist + juce::String::fromUTF8 (" — ") + track->info.title
                                                             : track->info.title;
                    info = describeTrack (track->info);
                    if (deck.getKey().isNotEmpty())
                        info << juce::String::fromUTF8 (" · ") << deck.getKey();
                    if (playback.nativeBpm > 0.0)
                        info << juce::String::fromUTF8 (" · origine ") << ui::formatBpm (playback.nativeBpm) << " BPM";
                }
                break;
            case Deck::State::failed:
                title = fr ("Chargement impossible");
                info = deck.getErrorMessage();
                break;
        }
        g.drawText (title, header, juce::Justification::centredLeft, true);
        g.setColour (deck.getState() == Deck::State::failed ? theme::error : theme::textSecondary);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (info, infoArea, juce::Justification::centredLeft, true);

        // Temps écoulé et restant
        if (playback.hasTrack)
        {
            auto times = timeArea;
            g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
            g.setColour (theme::textPrimary);
            g.drawText (ui::formatClock (playback.position), times.removeFromLeft (times.getWidth() / 2),
                        juce::Justification::centredLeft, false);
            const auto remaining = playback.length - playback.position;
            g.setColour (remaining < 30.0 && playback.playing ? theme::error : theme::textSecondary);
            g.drawText ("-" + ui::formatClock (remaining), times, juce::Justification::centredRight, false);
        }

        // À droite du BPM : écart de pitch.
        if (playback.hasTrack)
        {
            auto pitchInfo = pitchInfoArea.reduced (4, 0);
            g.setColour (theme::textSecondary);
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText ("PITCH", pitchInfo.removeFromTop (pitchInfo.getHeight() / 2), juce::Justification::bottomLeft, false);
            g.setColour (std::abs (playback.pitchPercent) < 0.005 ? theme::textSecondary : theme::textPrimary);
            g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
            g.drawText ((playback.pitchPercent >= 0.0 ? "+" : "") + juce::String (playback.pitchPercent, 2) + " %", pitchInfo,
                        juce::Justification::topLeft, false);
        }

        const bool showNotice = notice.isNotEmpty() && juce::Time::getMillisecondCounter() < noticeUntil;
        juce::String footer = showNotice ? notice : juce::String();
        if (! showNotice && controls.sync.load())
            switch (playback.syncStatus)
            {
                case SyncStatus::noBpm:      footer = fr ("SYNC : BPM du morceau inconnu (bouton BPM)"); break;
                case SyncStatus::noMaster:   footer = fr ("SYNC : pas d'horloge Master (deck Master sans BPM)"); break;
                case SyncStatus::outOfRange: footer = fr ("SYNC : hors de la plage de pitch, élargissez-la (±%)"); break;
                default: break;
            }
        g.setColour (footer.startsWith ("SYNC") || showNotice ? theme::error : theme::textSecondary);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (footer, footerArea, juce::Justification::centredLeft, true);
    }

    void DeckComponent::resized()
    {
        auto area = getLocalBounds().reduced (theme::gap / 2).reduced (10, 6);
        const auto h = area.getHeight();
        const auto row = juce::jlimit (20, 28, h / 12);

        headerArea = area.removeFromTop (row);
        loadButton.setBounds (headerArea.removeFromRight (78).reduced (0, 1));
        headerArea.removeFromRight (4);
        ejectButton.setBounds (headerArea.removeFromRight (64).reduced (0, 1));
        headerArea.removeFromRight (6);
        infoArea = area.removeFromTop (16);
        footerArea = area.removeFromBottom (14);

        auto transport = area.removeFromBottom (juce::jlimit (28, 40, h / 8));
        cueButton.setBounds (transport.removeFromLeft (72));
        transport.removeFromLeft (6);
        playButton.setBounds (transport.removeFromLeft (72));
        jumpForwardButton.setBounds (transport.removeFromRight (40).reduced (1, 4));
        jumpBackButton.setBounds (transport.removeFromRight (40).reduced (1, 4));

        area.removeFromBottom (4);
        auto loopRow = area.removeFromBottom (row);
        const auto loopWidth = loopRow.getWidth() / 7;
        for (auto* b : { &halveButton, &loopButton, &doubleButton, &loopInButton, &loopOutButton, &reloopButton })
            b->setBounds (loopRow.removeFromLeft (b == &loopButton || b == &reloopButton ? loopWidth * 3 / 2 : loopWidth).reduced (1, 0));

        area.removeFromBottom (4);
        overview.setBounds (area.removeFromBottom (juce::jlimit (18, 30, h / 10)));
        area.removeFromBottom (4);

        // Corps : jog à gauche, réglages au centre, pitch à droite.
        auto pitchColumn = area.removeFromRight (40);
        rangeButton.setBounds (pitchColumn.removeFromBottom (20));
        pitchFader.setBounds (pitchColumn.reduced (4, 2));

        const auto jogSize = juce::jmin (area.getHeight(), area.getWidth() / 2);
        jog.setBounds (area.removeFromLeft (jogSize));
        area.removeFromLeft (8);
        area.removeFromRight (4);

        timeArea = area.removeFromTop (juce::jmin (24, area.getHeight() / 5));
        area.removeFromTop (2);
        auto bpmRow = area.removeFromTop (juce::jlimit (26, 40, area.getHeight() / 3));
        pitchInfoArea = bpmRow.removeFromRight (juce::jmin (64, bpmRow.getWidth() / 3));
        bpmEdit.setBounds (bpmRow.reduced (0, 1));
        area.removeFromTop (4);
        const auto buttonHeight = juce::jlimit (18, 26, area.getHeight() / 2 - 4);
        auto row1 = area.removeFromTop (buttonHeight);
        syncButton.setBounds (row1.removeFromLeft (row1.getWidth() / 2).reduced (1, 0));
        masterButton.setBounds (row1.reduced (1, 0));
        area.removeFromTop (4);
        auto row2 = area.removeFromTop (buttonHeight);
        const auto third = row2.getWidth() / 3;
        keyLockButton.setBounds (row2.removeFromLeft (third).reduced (1, 0));
        quantizeButton.setBounds (row2.removeFromLeft (third).reduced (1, 0));
        bpmButton.setBounds (row2.reduced (1, 0));
    }

    void DeckComponent::timerCallback()
    {
        const auto previous = playback;
        playback = engine.getDeckState (deck.getIndex());

        const bool atCue = playback.hasTrack && std::abs (playback.position - playback.cuePoint) < 0.02;
        playButton.setShowsPause (playback.playing);
        playButton.setLit (playback.playing);
        cueButton.setLit (atCue && ! playback.playing);
        playButton.setEnabled (playback.hasTrack);
        cueButton.setEnabled (playback.hasTrack);
        ejectButton.setEnabled (deck.getState() != Deck::State::empty && ! playback.playing);

        // Fin du SYNC : le fader reprend le pitch réel, sans saut de tempo.
        const bool syncOn = controls.sync.load();
        if (previous.syncStatus == SyncStatus::locked && playback.syncStatus != SyncStatus::locked && ! syncOn)
        {
            const auto range = (double) controls.pitchRange.load();
            pitchFader.setValue (juce::jlimit (-1.0, 1.0, -previous.pitchPercent / range), juce::sendNotificationSync);
        }

        syncButton.setToggleState (syncOn, juce::dontSendNotification);
        syncButton.setColour (juce::TextButton::buttonOnColourId,
                              playback.syncStatus == SyncStatus::locked ? juce::Colour (0xff38e08c) : theme::error);
        masterButton.setToggleState (playback.syncStatus == SyncStatus::master, juce::dontSendNotification);
        keyLockButton.setToggleState (controls.keyLock.load(), juce::dontSendNotification);
        quantizeButton.setToggleState (controls.quantize.load(), juce::dontSendNotification);
        loopButton.setButtonText ("LOOP " + beatsLabel (loopBeats));
        loopButton.setToggleState (playback.looping, juce::dontSendNotification);
        reloopButton.setButtonText (playback.looping ? "EXIT" : "RELOOP");
        if (! bpmEdit.isBeingEdited())
            bpmEdit.setText (playback.hasTrack ? ui::formatBpm (playback.bpm) : juce::String ("--.--"), juce::dontSendNotification);
        if (previous.hasTrack != playback.hasTrack)
            bpmEdit.setEditable (playback.hasTrack, playback.hasTrack, false);
        const auto range = (int) controls.pitchRange.load();
        rangeButton.setButtonText (juce::String::fromUTF8 ("±") + juce::String (range) + " %");

        jog.update (playback);
        overview.update (engine.getDeckTrack (deck.getIndex()), playback);

        if (juce::Time::getMillisecondCounter() >= noticeUntil)
            notice.clear();
        if (deck.getState() == Deck::State::loading || std::abs (previous.position - playback.position) > 0.05
            || previous.playing != playback.playing || previous.hasTrack != playback.hasTrack
            || previous.nativeBpm != playback.nativeBpm || previous.syncStatus != playback.syncStatus
            || std::abs (previous.pitchPercent - playback.pitchPercent) > 0.005)
            repaint();
    }

    void DeckComponent::showBpmMenu()
    {
        if (! playback.hasTrack)
        {
            showNotice (fr ("Chargez d'abord un morceau."));
            return;
        }
        juce::PopupMenu menu;
        menu.addSectionHeader (fr ("BPM du morceau : ") + ui::formatBpm (playback.nativeBpm));
        menu.addItem (1, fr ("Saisir le BPM du morceau…"));
        menu.addItem (2, fr ("×2 (double tempo)"), playback.nativeBpm > 0.0);
        menu.addItem (3, fr ("×½ (demi-tempo)"), playback.nativeBpm > 0.0);
        menu.addSeparator();
        menu.addItem (4, fr ("Caler la grille : un temps tombe ici"), playback.nativeBpm > 0.0);
        menu.addItem (5, fr ("Effacer le BPM et la grille"), playback.nativeBpm > 0.0);

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (bpmButton), [this] (int choice)
        {
            switch (choice)
            {
                case 1:
                {
                    auto* window = new juce::AlertWindow (fr ("BPM du morceau"), fr ("Tempo d'origine du morceau (ex. : 124,00)"),
                                                          juce::MessageBoxIconType::NoIcon, this);
                    window->addTextEditor ("bpm", playback.nativeBpm > 0.0 ? juce::String (playback.nativeBpm, 2) : juce::String());
                    window->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                    window->addButton (fr ("Annuler"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
                    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result)
                    {
                        if (result == 1)
                            setNativeBpm (window->getTextEditorContents ("bpm").replaceCharacter (',', '.').getDoubleValue());
                    }), true);
                    break;
                }
                case 2: setNativeBpm (playback.nativeBpm * 2.0); break;
                case 3: setNativeBpm (playback.nativeBpm * 0.5); break;
                case 4: command (AudioCommand::Type::anchorBeatgrid); break;
                case 5: engine.setDeckBeatgrid (deck.getIndex(), 0.0, 0.0); break;
                default: break;
            }
        });
    }

    void DeckComponent::setNativeBpm (double value)
    {
        const auto cleaned = bpm::clean (value);
        if (cleaned <= 0.0)
        {
            showNotice (fr ("BPM non valable."));
            return;
        }
        engine.setDeckBeatgrid (deck.getIndex(), cleaned, playback.firstBeat);
    }

    void DeckComponent::applyTypedBpm (const juce::String& text)
    {
        const auto wanted = bpm::clean (text.replaceCharacter (',', '.').getDoubleValue());
        if (! playback.hasTrack)
            return;
        if (wanted <= 0.0)
        {
            showNotice (fr ("BPM non valable."));
            return;
        }
        if (playback.nativeBpm <= 0.0)
        {
            // Morceau sans BPM connu : la valeur tapée devient son BPM (pitch à 0).
            setNativeBpm (wanted);
            pitchFader.setValue (0.0, juce::sendNotificationSync);
            return;
        }

        // Le tempo tapé s'applique tout de suite : pitch (et plage, si elle est trop petite).
        const auto percent = (wanted / playback.nativeBpm - 1.0) * 100.0;
        auto range = (double) controls.pitchRange.load();
        if (std::abs (percent) > range)
            for (size_t i = 0; i < bpm::pitchRanges.size(); ++i)
                if (bpm::pitchRanges[i] >= std::abs (percent) || i + 1 == bpm::pitchRanges.size())
                {
                    range = bpm::pitchRanges[i];
                    rangeIndex = (int) i;
                    break;
                }
        if (std::abs (percent) > range)
            showNotice (fr ("Tempo hors de la plage du pitch (±50 %) : limité."));
        controls.pitchRange = (float) range;
        if (controls.sync.load())
        {
            controls.sync = false;
            showNotice (fr ("SYNC coupé : tempo tapé à la main."));
        }
        pitchFader.setValue (juce::jlimit (-1.0, 1.0, -percent / range), juce::sendNotificationSync);
    }

    void DeckComponent::showNotice (const juce::String& text)
    {
        notice = text;
        noticeUntil = juce::Time::getMillisecondCounter() + 4000;
        repaint();
    }

    bool DeckComponent::isInterestedInFileDrag (const juce::StringArray& files)
    {
        for (const auto& path : files)
            if (juce::File::isAbsolutePath (path) && canLoadFile (manager.getFormats(), juce::File (path)))
                return true;
        return false;
    }

    void DeckComponent::fileDragEnter (const juce::StringArray&, int, int) { isDragOver = true; repaint(); }
    void DeckComponent::fileDragExit (const juce::StringArray&)           { isDragOver = false; repaint(); }

    void DeckComponent::filesDropped (const juce::StringArray& files, int, int)
    {
        isDragOver = false;
        repaint();
        for (const auto& path : files)
            if (juce::File::isAbsolutePath (path) && canLoadFile (manager.getFormats(), juce::File (path)))
            {
                loadFile (juce::File (path));
                return;
            }
    }

    bool DeckComponent::isInterestedInDragSource (const SourceDetails& details)
    {
        return details.description.toString().startsWith ("track:");
    }

    void DeckComponent::itemDropped (const SourceDetails& details)
    {
        isDragOver = false;
        repaint();
        loadFile (juce::File (details.description.toString().fromFirstOccurrenceOf ("track:", false, false)));
    }

    void DeckComponent::chooseFile()
    {
        if (refuseIfPlaying())
            return;
        auto folder = manager.getLastBrowseFolder();
        if (! folder.isDirectory())
            folder = juce::File::getSpecialLocation (juce::File::userMusicDirectory);
        chooser = std::make_unique<juce::FileChooser> (fr ("Charger un morceau sur le ") + deck.getName(), folder,
                                                       manager.getFormats().getWildcardForAllFormats());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fileChooser)
                              {
                                  const auto result = fileChooser.getResult();
                                  if (result.existsAsFile())
                                      loadFile (result);
                              });
    }

    bool DeckComponent::loadFile (const juce::File& file)
    {
        if (refuseIfPlaying())
            return false;
        if (! file.existsAsFile())
        {
            showNotice (fr ("Fichier introuvable : ") + file.getFileName());
            return false;
        }
        manager.setLastBrowseFolder (file.getParentDirectory());
        deck.load (file);
        return true;
    }

    bool DeckComponent::refuseIfPlaying()
    {
        if (! engine.getDeckState (deck.getIndex()).playing)
            return false;
        showNotice (fr ("Le ") + deck.getName() + fr (" joue : mettez-le en pause pour changer de morceau."));
        return true;
    }

    void DeckComponent::deckChanged (Deck&)
    {
        updateControls();
        repaint();
    }

    void DeckComponent::updateControls()
    {
        const auto state = deck.getState();
        ejectButton.setEnabled (state != Deck::State::empty);
        ejectButton.setButtonText (state == Deck::State::loading ? fr ("Annuler") : fr ("Éjecter"));
        switch (state)
        {
            case Deck::State::empty:   setDescription (fr ("Vide")); break;
            case Deck::State::loading: setDescription (fr ("Chargement de ") + deck.getFile().getFileName()); break;
            case Deck::State::loaded:  setDescription (deck.getFile().getFileName()); break;
            case Deck::State::failed:  setDescription (deck.getErrorMessage()); break;
        }
    }
}
