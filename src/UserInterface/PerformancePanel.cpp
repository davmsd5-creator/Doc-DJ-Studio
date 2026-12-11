// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/PerformancePanel.h"

#include "Core/Text.h"
#include "DeckManager/DeckManager.h"
#include "EffectsEngine/SampleLibrary.h"
#include "Settings/AppSettings.h"
#include "StemsEngine/StemsService.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    namespace
    {
        const juce::Colour stemColours[] = { juce::Colour (0xffff5cc8), juce::Colour (0xffffd93d), juce::Colour (0xff4cd964),
                                             juce::Colour (0xffff8de0), juce::Colour (0xffff9b3d), juce::Colour (0xff3dd6ff),
                                             juce::Colour (0xffa45cff), juce::Colour (0xff4d7cff) };
        const juce::Colour fxColour { 0xffa45cff };
        constexpr int firstPadFxSlot = 1;   // emplacement 0 : pad FX de l'onglet STEMS

        juce::String beatsLabel (float beats)
        {
            if (beats >= 1.0f)
                return juce::String ((int) beats);
            return "1/" + juce::String (juce::roundToInt (1.0f / beats));
        }

        /** Réglages d'origine des 8 pads STEMS+FX. */
        std::array<int, 4> defaultFxPad (int index)
        {
            static const int defaults[8][4] = {   // kind, effet, source, fonction STEMS
                { 0, FxParameters::echo,    FxParameters::vocal,        0 },
                { 0, FxParameters::reverb,  FxParameters::vocal,        0 },
                { 0, FxParameters::roll,    FxParameters::instrumental, 0 },
                { 0, FxParameters::flanger, FxParameters::instrumental, 0 },
                { 0, FxParameters::phaser,  FxParameters::vocal,        0 },
                { 0, FxParameters::crush,   FxParameters::instrumental, 0 },
                { 1, 0, 0, PerformancePanel::instrumental },
                { 1, 0, 0, PerformancePanel::acapella },
            };
            return { defaults[index][0], defaults[index][1], defaults[index][2], defaults[index][3] };
        }
    }

    // ------------------------------------------------------------------ pad

    class PerformancePanel::Pad final : public juce::Component
    {
    public:
        Pad (PerformancePanel& p, int position) : owner (p), index (position)
        {
            setRepaintsOnMouseActivity (true);
        }

        PadLook look;

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (2.0f);
            const bool target = owner.dragOver == index || owner.dropTarget == index;

            // Voyant au-dessus du pad.
            auto ledArea = r.removeFromTop (7.0f).withSizeKeepingCentre (juce::jmin (26.0f, r.getWidth() * 0.4f), 4.0f);
            r.removeFromTop (2.0f);
            g.setColour (look.led ? look.colour : theme::border);
            g.fillRoundedRectangle (ledArea, 2.0f);
            if (look.led)
            {
                g.setColour (look.colour.withAlpha (0.35f));
                g.fillRoundedRectangle (ledArea.expanded (2.0f, 1.5f), 3.0f);
            }

            auto body = look.lit ? look.colour : look.colour.withMultipliedSaturation (0.55f).withAlpha (look.enabled ? 0.22f : 0.08f);
            if (owner.dragFrom == index)
                body = body.withAlpha (0.1f);
            g.setColour (look.lit ? body : theme::panelRaised);
            g.fillRoundedRectangle (r, 6.0f);
            if (! look.lit)
            {
                g.setColour (body);
                g.fillRoundedRectangle (r, 6.0f);
            }
            g.setColour (target ? juce::Colours::white : (isMouseOver() ? look.colour.brighter (0.3f) : look.colour.withAlpha (0.55f)));
            g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, target ? 2.5f : 1.2f);
            if (owner.arranging)
            {
                g.setColour (theme::textSecondary.withAlpha (0.8f));
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (juce::String::fromUTF8 ("⠿"), r.reduced (4.0f, 2.0f), juce::Justification::topRight, false);
            }

            const auto textColour = look.lit ? juce::Colours::black : (look.enabled ? theme::textPrimary : theme::textSecondary);
            g.setColour (textColour);
            auto text = r.reduced (4.0f, 2.0f);
            const auto big = juce::jlimit (10.0f, 14.0f, r.getHeight() * 0.3f);
            if (look.sub.isNotEmpty())
            {
                g.setFont (juce::FontOptions (big, juce::Font::bold));
                g.drawFittedText (look.label, text.removeFromTop (text.getHeight() * 0.6f).toNearestInt(), juce::Justification::centredBottom, 1, 0.7f);
                g.setColour (textColour.withAlpha (0.75f));
                g.setFont (juce::FontOptions (big * 0.72f));
                g.drawFittedText (look.sub, text.toNearestInt(), juce::Justification::centredTop, 1, 0.7f);
            }
            else
            {
                g.setFont (juce::FontOptions (big, juce::Font::bold));
                g.drawFittedText (look.label, text.toNearestInt(), juce::Justification::centred, 2, 0.7f);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override { owner.padDown (index, e); }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! owner.arranging || owner.dragFrom != index)
                return;
            const auto over = owner.padAt (e.getEventRelativeTo (&owner).getPosition());
            if (over != owner.dragOver)
            {
                owner.dragOver = over;
                owner.repaint();
                for (auto& p : owner.pads)
                    p->repaint();
            }
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            if (owner.arranging && owner.dragFrom == index)
            {
                if (owner.dragOver >= 0 && owner.dragOver != index)
                    owner.swapPads (index, owner.dragOver);
                owner.dragFrom = owner.dragOver = -1;
                for (auto& p : owner.pads)
                    p->repaint();
                return;
            }
            owner.padUp (index);
        }

    private:
        PerformancePanel& owner;
        const int index;
    };

    // ------------------------------------------------------------------ panneau

    PerformancePanel::PerformancePanel (AppServices& appServices, SampleLibrary& sampleLibrary, int deckIndex, juce::Colour accentColour)
        : services (appServices), samples (sampleLibrary), deck (deckIndex), accent (accentColour),
          controls (appServices.engine->getDeckControls (deckIndex))
    {
        for (auto& tabOrder : order)
            for (int i = 0; i < numPads; ++i)
                tabOrder[(size_t) i] = i;
        fxPadSlot.fill (-1);
        stemFx.effect = FxParameters::echo;
        stemFx.source = FxParameters::vocal;
        for (int i = 0; i < numPads; ++i)
        {
            const auto d = defaultFxPad (i);
            fxPads[(size_t) i] = { d[0], d[1], d[2], d[3], i < 2 ? 1.0f : 0.5f };
        }
        loadState();

        auto setUp = [this] (juce::TextButton& b, const juce::String& text, const juce::String& tip, float font)
        {
            b.setButtonText (text);
            b.setTooltip (tip);
            ui::styleButton (b, accent, font);
            addAndMakeVisible (b);
        };
        for (int t = 0; t < numTabs; ++t)
        {
            setUp (tabButtons[(size_t) t], getTabName (t), fr ("Onglet de pads ") + getTabName (t), 11.0f);
            tabButtons[(size_t) t].onClick = [this, t] { setTab ((Tab) t); };
        }
        setUp (arrangeButton, fr ("DÉPLACER"), fr ("Mode déplacement : glissez un pad sur un autre pour les échanger "
                                                  "(les pads ne se déclenchent pas dans ce mode)"), 10.0f);
        arrangeButton.onClick = [this]
        {
            arranging = ! arranging;
            dragFrom = dragOver = -1;
            for (auto& p : pads)
                p->repaint();
        };
        setUp (resetButton, juce::String::fromUTF8 ("↺"), fr ("Remettre la disposition d'origine de cet onglet"), 13.0f);
        resetButton.onClick = [this] { resetLayout(); };
        setUp (bankButton, fr ("BANQUE"), fr ("Banque de samples jouée par ce deck"), 10.0f);
        bankButton.onClick = [this] { showBankMenu(); };
        setUp (syncButton, "SYNC", fr ("Synchro du tempo des samples : aucune, Deck A, Deck B ou Master. "
                                      "Le pad part toujours tout de suite."), 10.0f);
        syncButton.onClick = [this] { showSyncMenu(); };

        for (int i = 0; i < numPads; ++i)
        {
            pads[(size_t) i] = std::make_unique<Pad> (*this, i);
            addAndMakeVisible (*pads[(size_t) i]);
        }
        setTab (tab);
        startTimerHz (20);
    }

    PerformancePanel::~PerformancePanel()
    {
        saveState();
    }

    bool PerformancePanel::isOn (Tab t, int function) const
    {
        function = juce::jlimit (0, numPads - 1, function);
        switch (t)
        {
            case hotCues: return playback.hasTrack && playback.hotCues[(size_t) function] >= 0.0;
            case stems:   return isStemFunctionOn (function);
            case stemsFx:
            {
                const auto& c = fxPads[(size_t) function];
                if (c.kind == 1)
                    return isStemFunctionOn (c.stemFunction);
                const auto slot = fxPadSlot[(size_t) function];
                return slot >= 0 && services.engine->getPadFxParameters (deck, slot).on.load();
            }
            case sampler: return ! samples.getBank (samples.getDeckBank (deck)).slots[(size_t) function].isEmpty();
            default:      return false;
        }
    }

    juce::String PerformancePanel::getTabName (int t)
    {
        static const char* names[] = { "HOT CUES", "STEMS", "STEMS+FX", "SAMPLER" };
        return names[juce::jlimit (0, numTabs - 1, t)];
    }

    juce::String PerformancePanel::getStemFunctionName (int function)
    {
        static const char* names[] = { "VOCAL", "MELODY", "BASS", "ACAPELLA", "KICK", "HI-HAT", "FX", "INSTRUMENTAL" };
        return names[juce::jlimit (0, numPads - 1, function)];
    }

    void PerformancePanel::setTab (Tab newTab)
    {
        tab = newTab;
        for (int t = 0; t < numTabs; ++t)
            tabButtons[(size_t) t].setToggleState (t == (int) tab, juce::dontSendNotification);
        bankButton.setVisible (tab == sampler);
        syncButton.setVisible (tab == sampler);
        dragFrom = dragOver = -1;
        if (services.settings != nullptr)
            services.settings->setString ("pads." + juce::String (deck) + ".tab", juce::String ((int) tab));
        resized();
        timerCallback();
    }

    // ------------------------------------------------------------------ dessin

    void PerformancePanel::paint (juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat().reduced ((float) theme::gap * 0.5f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, theme::cornerRadius);
        g.setColour (accent.withAlpha (0.45f));
        g.drawRoundedRectangle (r.reduced (0.75f), theme::cornerRadius, 1.2f);

        g.setColour (statusText.startsWith ("!") ? theme::error : theme::textSecondary);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (statusText.trimCharactersAtStart ("!"), statusArea, juce::Justification::centredLeft, true);
    }

    void PerformancePanel::resized()
    {
        auto area = getLocalBounds().reduced (theme::gap / 2).reduced (8, 5);
        auto tabsRow = area.removeFromTop (juce::jlimit (18, 24, area.getHeight() / 7));
        resetButton.setBounds (tabsRow.removeFromRight (26).reduced (1, 0));
        arrangeButton.setBounds (tabsRow.removeFromRight (70).reduced (1, 0));
        tabsRow.removeFromRight (4);
        const auto tabWidth = tabsRow.getWidth() / numTabs;
        for (auto& b : tabButtons)
            b.setBounds (tabsRow.removeFromLeft (tabWidth).reduced (1, 0));

        area.removeFromTop (3);
        statusArea = area.removeFromTop (16);
        if (tab == sampler)
        {
            auto tools = statusArea;
            syncButton.setBounds (tools.removeFromRight (86).reduced (1, 0));
            bankButton.setBounds (tools.removeFromRight (juce::jmin (150, tools.getWidth() / 2)).reduced (1, 0));
            statusArea = tools;
        }
        area.removeFromTop (2);

        // 8 pads : 2 rangées de 4, rangés selon la disposition de l'onglet.
        const auto padWidth = area.getWidth() / 4, padHeight = area.getHeight() / 2;
        for (int position = 0; position < numPads; ++position)
            pads[(size_t) position]->setBounds (area.getX() + (position % 4) * padWidth, area.getY() + (position / 4) * padHeight,
                                                padWidth, padHeight);
    }

    int PerformancePanel::padAt (juce::Point<int> p) const
    {
        for (int i = 0; i < numPads; ++i)
            if (pads[(size_t) i]->getBounds().contains (p))
                return i;
        return -1;
    }

    PerformancePanel::PadLook PerformancePanel::lookFor (int function) const
    {
        PadLook look;
        switch (tab)
        {
            case hotCues:
            {
                const bool set = playback.hasTrack && playback.hotCues[(size_t) function] >= 0.0;
                look.label = "CUE " + juce::String (function + 1);
                look.sub = set ? ui::formatClock (playback.hotCues[(size_t) function]) : fr ("vide");
                look.colour = ui::hotCueColours[(size_t) function];
                look.lit = set;
                look.led = set;
                look.enabled = playback.hasTrack;
                break;
            }
            case stems:
            {
                look.label = getStemFunctionName (function);
                look.colour = stemColours[function];
                if (function == fx)
                {
                    look.label = juce::String ("FX ") + FxParameters::getName (stemFx.effect);
                    look.sub = juce::String::fromUTF8 ("→ ") + FxParameters::getSourceName (stemFx.source);
                }
                const bool on = isStemFunctionOn (function);
                look.lit = on && playback.stemsActive;
                look.led = on;
                look.enabled = playback.stemsActive;
                break;
            }
            case stemsFx:
            {
                const auto& c = fxPads[(size_t) function];
                if (c.kind == 0)
                {
                    look.label = FxParameters::getName (c.effect);
                    look.sub = juce::String::fromUTF8 ("→ ") + FxParameters::getSourceName (c.source) + " · " + beatsLabel (c.beats);
                    look.colour = fxColour;
                    const auto slot = fxPadSlot[(size_t) function];
                    look.led = look.lit = slot >= 0 && services.engine->getPadFxParameters (deck, slot).on.load();
                    look.enabled = playback.hasTrack && (c.source == FxParameters::ensemble || playback.stemsActive);
                }
                else
                {
                    look.label = getStemFunctionName (c.stemFunction);
                    look.sub = "STEMS";
                    look.colour = stemColours[c.stemFunction];
                    look.led = isStemFunctionOn (c.stemFunction);
                    look.lit = look.led && playback.stemsActive;
                    look.enabled = playback.stemsActive;
                }
                break;
            }
            case sampler:
            {
                const auto& slot = samples.getBank (samples.getDeckBank (deck)).slots[(size_t) function];
                look.label = slot.isEmpty() ? fr ("vide") : slot.name;
                look.sub = slot.isEmpty() ? juce::String() : (slot.bpm > 0.0 ? juce::String (slot.bpm, 1) + " BPM" : juce::String());
                look.colour = slot.colour;
                look.lit = samples.isPlaying (deck, function);
                look.led = ! slot.isEmpty();
                look.enabled = ! slot.isEmpty();
                break;
            }
            default:
                break;
        }
        return look;
    }

    void PerformancePanel::timerCallback()
    {
        playback = services.engine->getDeckState (deck);

        // Pads d'effet éteints par ailleurs (emplacement repris) : on oublie l'emplacement.
        for (int i = 0; i < numPads; ++i)
            if (const auto slot = fxPadSlot[(size_t) i]; slot >= 0 && ! services.engine->getPadFxParameters (deck, slot).on.load())
                fxPadSlot[(size_t) i] = -1;

        for (int position = 0; position < numPads; ++position)
        {
            auto& pad = *pads[(size_t) position];
            const auto look = lookFor (order[(size_t) tab][(size_t) position]);
            if (look.label != pad.look.label || look.sub != pad.look.sub || look.lit != pad.look.lit || look.led != pad.look.led
                || look.enabled != pad.look.enabled || look.colour != pad.look.colour)
            {
                pad.look = look;
                pad.repaint();
            }
        }

        juce::String text;
        if (tab == stems || tab == stemsFx)
        {
            if (services.stems == nullptr)
                text = fr ("!Stems indisponibles");
            else
            {
                const auto status = services.stems->getStatus (deck);
                switch (status.state)
                {
                    case StemsService::State::ready:
                        text = playback.stemsActive ? fr ("Stems prêts") : status.message;
                        break;
                    case StemsService::State::failed:
                        text = "!" + status.message;
                        break;
                    case StemsService::State::idle:
                        text = playback.hasTrack ? fr ("Appuyez sur un pad pour préparer les stems de ce morceau")
                                                 : fr ("Chargez un morceau");
                        break;
                    default:
                        text = status.message;
                        break;
                }
            }
        }
        else if (tab == hotCues)
            text = playback.hasTrack ? fr ("Clic : poser / sauter · Maj+clic ou clic droit : effacer") : fr ("Chargez un morceau");
        else
        {
            const auto sync = samples.getDeckSync (deck);
            static const char* syncNames[] = { "SYNC", "SYNC A", "SYNC B", "SYNC M" };
            syncButton.setButtonText (syncNames[juce::jlimit (0, 3, sync)]);
            syncButton.setToggleState (sync != 0, juce::dontSendNotification);
            bankButton.setButtonText (samples.getBank (samples.getDeckBank (deck)).name);
            const auto tempo = samples.getSyncTempo (deck);
            text = sync == 0 ? fr ("Tempo d'origine") : (tempo > 0.0 ? juce::String (tempo, 1) + " BPM" : fr ("!Pas de tempo"));
        }
        if (arranging)
            text = fr ("Glissez un pad sur un autre pour les échanger");
        if (text != statusText)
        {
            statusText = text;
            repaint (statusArea);
        }
        arrangeButton.setToggleState (arranging, juce::dontSendNotification);
    }

    // ------------------------------------------------------------------ pads

    void PerformancePanel::padDown (int position, const juce::MouseEvent& e)
    {
        if (arranging)
        {
            dragFrom = position;
            dragOver = -1;
            return;
        }
        if (e.mods.isPopupMenu())
        {
            showPadMenu (position);
            return;
        }
        const auto function = order[(size_t) tab][(size_t) position];
        if (tab == hotCues)
            hotCue (function, true, e.mods.isShiftDown());
        else
            press (tab, function, true);
    }

    void PerformancePanel::padUp (int position)
    {
        if (tab == hotCues && ! arranging)
            hotCue (order[(size_t) tab][(size_t) position], false, false);
    }

    void PerformancePanel::press (Tab t, int function, bool pressed)
    {
        function = juce::jlimit (0, numPads - 1, function);
        switch (t)
        {
            case hotCues:      hotCue (function, pressed, false); break;
            case stems:        if (pressed) stemFunction (function); break;
            case stemsFx:      if (pressed) toggleFxPad (function); break;
            case sampler:      if (pressed) samples.trigger (deck, function); break;
            default:           break;
        }
        timerCallback();
    }

    void PerformancePanel::hotCue (int index, bool pressed, bool erase)
    {
        if (! playback.hasTrack)
            return;
        if (erase)
        {
            if (pressed)
                services.engine->deckCommand (AudioCommand::Type::deleteHotCue, deck, 0.0, 0.0, (std::uint64_t) index);
            return;
        }
        services.engine->deckCommand (AudioCommand::Type::hotCue, deck, pressed ? 1.0 : 0.0, 0.0, (std::uint64_t) index);
    }

    bool PerformancePanel::requestStemsIfNeeded()
    {
        if (playback.stemsActive || services.stems == nullptr)
            return playback.stemsActive;
        const auto status = services.stems->getStatus (deck);
        const bool busy = status.state == StemsService::State::waiting || status.state == StemsService::State::loading
                          || status.state == StemsService::State::downloading || status.state == StemsService::State::separating;
        if (! busy)
            if (const auto track = services.decks->getDeck (deck).getTrack())
                services.stems->request (deck, track, true);
        return false;
    }

    bool PerformancePanel::isStemFunctionOn (int function) const
    {
        bool anySolo = false;
        for (auto& s : controls.stemSolo)
            anySolo = anySolo || s.load();
        auto audible = [&] (int s) { return ! controls.stemMute[(size_t) s].load() && (! anySolo || controls.stemSolo[(size_t) s].load()); };
        switch (function)
        {
            case vocal:        return audible (StemSet::vocals);
            case melody:       return audible (StemSet::melody);
            case bass:         return audible (StemSet::bass);
            case acapella:     return controls.stemSolo[StemSet::vocals].load() && ! controls.stemSolo[StemSet::melody].load()
                                      && ! controls.stemSolo[StemSet::bass].load() && ! controls.stemSolo[StemSet::drums].load();
            case kick:         return audible (StemSet::drums) && ! controls.kickMute.load();
            case hihat:        return audible (StemSet::drums) && ! controls.hihatMute.load();
            case fx:           return services.engine->getPadFxParameters (deck, 0).on.load();
            case instrumental: return controls.stemMute[StemSet::vocals].load() && ! anySolo;
            default:           return false;
        }
    }

    void PerformancePanel::stemFunction (int function)
    {
        requestStemsIfNeeded();
        auto toggle = [] (std::atomic<bool>& flag) { flag = ! flag.load(); };
        switch (function)
        {
            case vocal:  toggle (controls.stemMute[StemSet::vocals]); break;
            case melody: toggle (controls.stemMute[StemSet::melody]); break;
            case bass:   toggle (controls.stemMute[StemSet::bass]); break;
            case kick:   toggle (controls.kickMute); break;
            case hihat:  toggle (controls.hihatMute); break;
            case fx:     toggleStemFx(); break;
            case acapella:
            {
                const bool on = isStemFunctionOn (acapella);
                for (auto& s : controls.stemSolo)
                    s = false;
                if (! on)
                {
                    controls.stemSolo[StemSet::vocals] = true;
                    controls.stemMute[StemSet::vocals] = false;
                }
                break;
            }
            case instrumental:
            {
                if (isStemFunctionOn (instrumental))
                    controls.stemMute[StemSet::vocals] = false;
                else
                {
                    for (auto& s : controls.stemSolo)
                        s = false;
                    for (int s = 0; s < StemSet::count; ++s)
                        controls.stemMute[(size_t) s] = s == StemSet::vocals;
                    controls.kickMute = false;
                    controls.hihatMute = false;
                }
                break;
            }
            default: break;
        }
    }

    void PerformancePanel::startEffect (int slot, const FxPad& config)
    {
        auto& p = services.engine->getPadFxParameters (deck, slot);
        p.type = config.effect;
        p.source = config.source;
        p.beats = config.beats;
        p.depth = 0.6f;
        p.deck = deck;
        p.on = true;
    }

    void PerformancePanel::toggleStemFx()
    {
        auto& p = services.engine->getPadFxParameters (deck, 0);
        if (p.on.load())
            p.on = false;
        else
        {
            if (stemFx.source != FxParameters::ensemble)
                requestStemsIfNeeded();
            startEffect (0, stemFx);
        }
    }

    void PerformancePanel::toggleFxPad (int index)
    {
        auto& c = fxPads[(size_t) index];
        if (c.kind == 1)
        {
            stemFunction (c.stemFunction);
            return;
        }
        if (const auto slot = fxPadSlot[(size_t) index]; slot >= 0)
        {
            services.engine->getPadFxParameters (deck, slot).on = false;
            fxPadSlot[(size_t) index] = -1;
            return;
        }
        if (c.source != FxParameters::ensemble)
            requestStemsIfNeeded();

        // Emplacement libre (1 à 3) ; sinon on reprend celui du pad allumé le plus ancien.
        int slot = -1;
        for (int s = firstPadFxSlot; s < AudioRenderer::numPadFx && slot < 0; ++s)
        {
            bool used = false;
            for (auto u : fxPadSlot)
                used = used || u == s;
            if (! used)
                slot = s;
        }
        if (slot < 0)
            for (int i = 0; i < numPads && slot < 0; ++i)
                if (fxPadSlot[(size_t) i] >= 0)
                {
                    slot = fxPadSlot[(size_t) i];
                    fxPadSlot[(size_t) i] = -1;
                }
        fxPadSlot[(size_t) index] = slot;
        startEffect (slot, c);
    }

    // ------------------------------------------------------------------ menus

    void PerformancePanel::showPadMenu (int position)
    {
        const auto function = order[(size_t) tab][(size_t) position];
        juce::PopupMenu menu;
        auto safe = juce::Component::SafePointer<PerformancePanel> (this);

        if (tab == hotCues)
        {
            menu.addItem (fr ("Effacer CUE ") + juce::String (function + 1), playback.hotCues[(size_t) function] >= 0.0,
                          false, [this, function] { hotCue (function, true, true); });
        }
        else if (tab == stems && function == fx)
        {
            juce::PopupMenu effects, sources;
            for (int t = 0; t < FxParameters::numTypes; ++t)
                effects.addItem (FxParameters::getName (t), true, stemFx.effect == t, [this, t] { stemFx.effect = t; saveState(); });
            for (int s = 0; s < FxParameters::numSources; ++s)
                sources.addItem (FxParameters::getSourceName (s), true, stemFx.source == s, [this, s] { stemFx.source = s; saveState(); });
            menu.addSubMenu (fr ("Effet"), effects);
            menu.addSubMenu (fr ("Source"), sources);
        }
        else if (tab == stemsFx)
        {
            auto& c = fxPads[(size_t) function];
            juce::PopupMenu effects, sources, beats, functions;
            for (int t = 0; t < FxParameters::numTypes; ++t)
                effects.addItem (FxParameters::getName (t), true, c.kind == 0 && c.effect == t, [this, function, t]
                {
                    fxPads[(size_t) function].kind = 0;
                    fxPads[(size_t) function].effect = t;
                    saveState();
                });
            for (int s = 0; s < FxParameters::numSources; ++s)
                sources.addItem (FxParameters::getSourceName (s), true, c.source == s, [this, function, s]
                {
                    fxPads[(size_t) function].source = s;
                    saveState();
                });
            for (float b : { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f })
                beats.addItem (beatsLabel (b) + fr (" temps"), true, std::abs (c.beats - b) < 0.01f, [this, function, b]
                {
                    fxPads[(size_t) function].beats = b;
                    saveState();
                });
            for (int f : { (int) vocal, (int) melody, (int) bass, (int) acapella, (int) kick, (int) hihat, (int) instrumental })
                functions.addItem (getStemFunctionName (f), true, c.kind == 1 && c.stemFunction == f, [this, function, f]
                {
                    fxPads[(size_t) function].kind = 1;
                    fxPads[(size_t) function].stemFunction = f;
                    saveState();
                });
            menu.addSectionHeader ("PAD " + juce::String (function + 1));
            menu.addSubMenu (fr ("Effet"), effects);
            menu.addSubMenu (fr ("Source de l'effet"), sources);
            menu.addSubMenu (fr ("Durée"), beats);
            menu.addSubMenu (fr ("Fonction STEMS"), functions);
            menu.addSeparator();
            menu.addItem (fr ("Réglage d'origine"), [this, function]
            {
                const auto d = defaultFxPad (function);
                fxPads[(size_t) function] = { d[0], d[1], d[2], d[3], function < 2 ? 1.0f : 0.5f };
                saveState();
            });
        }
        else if (tab == sampler)
        {
            const auto bank = samples.getDeckBank (deck);
            const auto& slot = samples.getBank (bank).slots[(size_t) function];
            menu.addSectionHeader (slot.isEmpty() ? fr ("Pad vide") : slot.name);
            menu.addItem (slot.isEmpty() ? fr ("Importer un son…") : fr ("Remplacer le son…"), [this, function]
            {
                auto chooser = std::make_shared<juce::FileChooser> (fr ("Choisir un son"), juce::File(), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg;*.m4a");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                      [this, chooser, function] (const juce::FileChooser& fc)
                {
                    if (fc.getResult().existsAsFile())
                        importToPad (function, fc.getResult());
                });
            });
            juce::PopupMenu builtIns;
            const auto names = SampleLibrary::getBuiltInNames();
            for (int i = 0; i < names.size(); ++i)
                builtIns.addItem (names[i], [this, bank, function, i] { samples.setBuiltIn (bank, function, i); });
            menu.addSubMenu (fr ("Son de départ"), builtIns);
            menu.addItem (fr ("Supprimer le son"), ! slot.isEmpty(), false, [this, bank, function] { samples.clearSlot (bank, function); });
            menu.addSeparator();
            menu.addItem (fr ("Renommer, couleur, volume, tempo : banque de samples à droite"), false, false, [] {});
        }
        else
            return;

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (pads[(size_t) position].get()), [safe] (int)
        {
            if (safe != nullptr)
                safe->timerCallback();
        });
    }

    void PerformancePanel::showBankMenu()
    {
        juce::PopupMenu menu;
        for (int b = 0; b < samples.getNumBanks(); ++b)
            menu.addItem (samples.getBank (b).name, true, samples.getDeckBank (deck) == b, [this, b] { samples.setDeckBank (deck, b); });
        menu.addSeparator();
        menu.addItem (fr ("Nouvelle banque"), [this] { samples.setDeckBank (deck, samples.addBank ({})); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (bankButton));
    }

    void PerformancePanel::showSyncMenu()
    {
        juce::PopupMenu menu;
        const char* names[] = { "Sans synchro (tempo d'origine)", "Deck A", "Deck B", "Master" };
        for (int s = 0; s <= (int) SamplerParameters::master; ++s)
            menu.addItem (fr (names[s]), true, samples.getDeckSync (deck) == s, [this, s] { samples.setDeckSync (deck, s); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (syncButton));
    }

    // ------------------------------------------------------------------ disposition

    void PerformancePanel::swapPads (int a, int b)
    {
        std::swap (order[(size_t) tab][(size_t) a], order[(size_t) tab][(size_t) b]);
        saveState();
        timerCallback();
    }

    void PerformancePanel::resetLayout()
    {
        for (int i = 0; i < numPads; ++i)
            order[(size_t) tab][(size_t) i] = i;
        saveState();
        timerCallback();
    }

    void PerformancePanel::loadState()
    {
        if (services.settings == nullptr)
            return;
        const auto prefix = "pads." + juce::String (deck) + ".";
        for (int t = 0; t < numTabs; ++t)
        {
            juce::StringArray items;
            items.addTokens (services.settings->getString (prefix + "order." + juce::String (t)), ",", {});
            std::array<bool, numPads> seen {};
            bool valid = items.size() == numPads;
            for (int i = 0; valid && i < numPads; ++i)
            {
                const auto f = items[i].getIntValue();
                valid = f >= 0 && f < numPads && ! seen[(size_t) f];
                if (valid)
                    seen[(size_t) f] = true;
            }
            if (valid)
                for (int i = 0; i < numPads; ++i)
                    order[(size_t) t][(size_t) i] = items[i].getIntValue();
        }
        for (int i = 0; i < numPads; ++i)
        {
            juce::StringArray v;
            v.addTokens (services.settings->getString (prefix + "fx." + juce::String (i)), ",", {});
            if (v.size() == 5)
                fxPads[(size_t) i] = { juce::jlimit (0, 1, v[0].getIntValue()), juce::jlimit (0, FxParameters::numTypes - 1, v[1].getIntValue()),
                                       juce::jlimit (0, FxParameters::numSources - 1, v[2].getIntValue()),
                                       juce::jlimit (0, numPads - 1, v[3].getIntValue()), juce::jlimit (0.125f, 8.0f, v[4].getFloatValue()) };
        }
        juce::StringArray v;
        v.addTokens (services.settings->getString (prefix + "stemfx"), ",", {});
        if (v.size() == 2)
        {
            stemFx.effect = juce::jlimit (0, FxParameters::numTypes - 1, v[0].getIntValue());
            stemFx.source = juce::jlimit (0, FxParameters::numSources - 1, v[1].getIntValue());
        }
        tab = (Tab) juce::jlimit (0, numTabs - 1, services.settings->getString (prefix + "tab", "0").getIntValue());
    }

    void PerformancePanel::saveState()
    {
        if (services.settings == nullptr)
            return;
        const auto prefix = "pads." + juce::String (deck) + ".";
        for (int t = 0; t < numTabs; ++t)
        {
            juce::StringArray items;
            for (auto f : order[(size_t) t])
                items.add (juce::String (f));
            services.settings->setString (prefix + "order." + juce::String (t), items.joinIntoString (","));
        }
        for (int i = 0; i < numPads; ++i)
        {
            const auto& c = fxPads[(size_t) i];
            services.settings->setString (prefix + "fx." + juce::String (i),
                                          juce::String (c.kind) + "," + juce::String (c.effect) + "," + juce::String (c.source) + ","
                                          + juce::String (c.stemFunction) + "," + juce::String (c.beats));
        }
        services.settings->setString (prefix + "stemfx", juce::String (stemFx.effect) + "," + juce::String (stemFx.source));
        services.settings->setString (prefix + "tab", juce::String ((int) tab));
        services.settings->save();
    }

    // ------------------------------------------------------------------ glisser-déposer vers le sampler

    void PerformancePanel::importToPad (int function, const juce::File& file)
    {
        juce::String error;
        if (! samples.importFile (samples.getDeckBank (deck), function, file, error))
        {
            statusText = "!" + error;
            repaint (statusArea);
        }
    }

    bool PerformancePanel::isInterestedInFileDrag (const juce::StringArray& files)
    {
        return ! files.isEmpty();
    }

    void PerformancePanel::fileDragMove (const juce::StringArray&, int x, int y)
    {
        const auto target = padAt ({ x, y });
        if (target != dropTarget)
        {
            dropTarget = target;
            for (auto& p : pads)
                p->repaint();
        }
    }

    void PerformancePanel::fileDragExit (const juce::StringArray&)
    {
        dropTarget = -1;
        for (auto& p : pads)
            p->repaint();
    }

    void PerformancePanel::filesDropped (const juce::StringArray& files, int x, int y)
    {
        dropTarget = -1;
        // Un fichier lâché sur un autre onglet : il va dans le sampler.
        if (tab != sampler)
            setTab (sampler);
        auto position = padAt ({ x, y });
        if (position < 0)
            position = 0;
        for (const auto& path : files)
        {
            if (position >= numPads)
                break;
            importToPad (order[(size_t) tab][(size_t) position++], juce::File (path));
        }
        for (auto& p : pads)
            p->repaint();
    }

    bool PerformancePanel::isInterestedInDragSource (const SourceDetails& details)
    {
        return details.description.toString().startsWith ("track:");
    }

    void PerformancePanel::itemDragMove (const SourceDetails& details)
    {
        fileDragMove ({}, details.localPosition.x, details.localPosition.y);
    }

    void PerformancePanel::itemDragExit (const SourceDetails&)
    {
        fileDragExit ({});
    }

    void PerformancePanel::itemDropped (const SourceDetails& details)
    {
        juce::StringArray files;
        for (auto line : juce::StringArray::fromLines (details.description.toString()))
            if (line.startsWith ("track:"))
                files.add (line.fromFirstOccurrenceOf ("track:", false, false));
        filesDropped (files, details.localPosition.x, details.localPosition.y);
    }
}
