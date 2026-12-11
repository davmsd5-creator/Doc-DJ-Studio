// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "MIDIManager/MidiMapping.h"

namespace docdj
{
    namespace
    {
        juce::String fr (const char* text) { return juce::String::fromUTF8 (text); }

        std::vector<MidiControlInfo> buildControls()
        {
            std::vector<MidiControlInfo> list;
            auto add = [&list] (const juce::String& id, const juce::String& label, MidiControlKind kind)
            {
                list.push_back ({ id, label, kind });
            };
            using K = MidiControlKind;

            for (int d = 1; d <= 2; ++d)
            {
                const auto p = "deck" + juce::String (d) + ".";
                const auto name = fr ("Deck ") + juce::String::charToString ((juce::juce_wchar) ('A' + d - 1)) + " : ";
                add (p + "play", name + fr ("lecture / pause"), K::button);
                add (p + "cue", name + "CUE", K::button);
                add (p + "start", name + fr ("retour au début"), K::button);
                add (p + "sync", name + "SYNC", K::button);
                add (p + "master", name + "MASTER", K::button);
                add (p + "keylock", name + "KEY LOCK", K::button);
                add (p + "quantize", name + "QUANTIZE", K::button);
                add (p + "pitch", name + fr ("fader de pitch"), K::absolute14);
                add (p + "pitchReset", name + fr ("pitch à 0 %"), K::button);
                add (p + "range", name + fr ("plage du pitch"), K::button);
                add (p + "bendDown", name + fr ("pitch bend −"), K::button);
                add (p + "bendUp", name + fr ("pitch bend +"), K::button);
                add (p + "jogTouch", name + fr ("jog : main posée"), K::button);
                add (p + "jogScratch", name + fr ("jog : scratch (main posée)"), K::relative);
                add (p + "jogNudge", name + fr ("jog : nudge (bord du jog)"), K::relative);
                add (p + "jogSearch", name + fr ("jog : recherche rapide"), K::relative);
                for (int i = 1; i <= 8; ++i)
                    add (p + "hotcue" + juce::String (i), name + fr ("hot cue ") + juce::String (i), K::button);
                for (int i = 1; i <= 8; ++i)
                    add (p + "hotcueDelete" + juce::String (i), name + fr ("effacer le hot cue ") + juce::String (i), K::button);
                add (p + "loopIn", name + "LOOP IN", K::button);
                add (p + "loopOut", name + "LOOP OUT", K::button);
                add (p + "autoLoop", name + fr ("boucle 4 temps / sortie"), K::button);
                add (p + "reloop", name + "RELOOP", K::button);
                add (p + "loopHalve", name + fr ("boucle ½"), K::button);
                add (p + "loopDouble", name + fr ("boucle ×2"), K::button);
                for (int i = 1; i <= 8; ++i)
                    add (p + "beatloop" + juce::String (i), name + fr ("pad boucle ") + juce::String (i), K::button);
                for (int i = 1; i <= 8; ++i)
                    add (p + "beatjump" + juce::String (i), name + fr ("pad saut ") + juce::String (i), K::button);
                add (p + "jumpBack", name + fr ("saut de 4 temps en arrière"), K::button);
                add (p + "jumpForward", name + fr ("saut de 4 temps en avant"), K::button);
                for (int i = 1; i <= 8; ++i)
                    add (p + "stempad" + juce::String (i), name + fr ("pad STEMS ") + juce::String (i), K::button);
                for (int i = 1; i <= 8; ++i)
                    add (p + "samplerpad" + juce::String (i), name + fr ("pad SAMPLER ") + juce::String (i), K::button);
                add (p + "partDrums", name + fr ("stems : DRUMS"), K::button);
                add (p + "partVocal", name + fr ("stems : VOCAL"), K::button);
                add (p + "partInst", name + fr ("stems : INST (Melody + Bass)"), K::button);
                for (int s = 1; s <= 4; ++s)
                    add (p + "stemLevel" + juce::String (s), name + fr ("niveau du stem ") + juce::String (s), K::absolute);
            }

            for (int c = 1; c <= 2; ++c)
            {
                const auto p = "mixer.ch" + juce::String (c) + ".";
                const auto name = fr ("Voie ") + juce::String (c) + " : ";
                add (p + "fader", name + fr ("volume"), K::absolute14);
                add (p + "trim", name + "TRIM", K::absolute14);
                add (p + "hi", name + "EQ HI", K::absolute14);
                add (p + "mid", name + "EQ MID", K::absolute14);
                add (p + "low", name + "EQ LOW", K::absolute14);
                add (p + "filter", name + fr ("filtre"), K::absolute14);
                add (p + "cue", name + fr ("CUE casque"), K::button);
            }
            add ("mixer.crossfader", fr ("Crossfader"), K::absolute14);
            add ("mixer.master", fr ("Volume Master"), K::absolute14);
            add ("mixer.cueMix", fr ("Casque : mélange CUE / Master"), K::absolute14);
            add ("mixer.phones", fr ("Volume casque"), K::absolute14);

            for (int u = 1; u <= 2; ++u)
            {
                const auto p = "fx" + juce::String (u) + ".";
                const auto name = "FX " + juce::String (u) + " : ";
                add (p + "on", name + "ON / OFF", K::button);
                add (p + "depth", name + fr ("dosage"), K::absolute14);
                add (p + "beatsDown", name + fr ("durée plus courte"), K::button);
                add (p + "beatsUp", name + fr ("durée plus longue"), K::button);
                add (p + "deckA", name + fr ("sur le Deck A"), K::button);
                add (p + "deckB", name + fr ("sur le Deck B"), K::button);
                for (const char* t : { "Echo", "Reverb", "Flanger", "Phaser", "Roll", "Crush" })
                    add (p + "type" + t, name + juce::String (t).toUpperCase(), K::button);
            }

            for (int i = 1; i <= 8; ++i)
                add ("sampler.pad" + juce::String (i), fr ("Sampler : pad ") + juce::String (i), K::button);
            add ("sampler.volume", fr ("Sampler : volume"), K::absolute);

            add ("library.scroll", fr ("Bibliothèque : parcourir"), K::relative);
            add ("library.loadA", fr ("Bibliothèque : charger sur le Deck A"), K::button);
            add ("library.loadB", fr ("Bibliothèque : charger sur le Deck B"), K::button);
            add ("clock.tap", fr ("Horloge : TAP"), K::button);
            return list;
        }
    }

    const std::vector<MidiControlInfo>& getMidiControls()
    {
        static const auto controls = buildControls();
        return controls;
    }

    const MidiControlInfo* findMidiControl (const juce::String& id)
    {
        for (const auto& c : getMidiControls())
            if (c.id == id)
                return &c;
        return nullptr;
    }

    juce::String MidiBinding::describe() const
    {
        return (isNote() ? "Note " : "CC ") + juce::String (number) + juce::String::fromUTF8 (" · canal ") + juce::String (channel() + 1);
    }

    void MidiMapping::bind (const MidiBinding& binding)
    {
        for (const auto& b : bindings)
            if (b.status == binding.status && b.number == binding.number && b.control == binding.control)
                return;
        bindings.push_back (binding);
    }

    void MidiMapping::unbindControl (const juce::String& control)
    {
        bindings.erase (std::remove_if (bindings.begin(), bindings.end(), [&] (const MidiBinding& b) { return b.control == control; }),
                        bindings.end());
    }

    void MidiMapping::unbindMessage (int status, int number)
    {
        bindings.erase (std::remove_if (bindings.begin(), bindings.end(),
                                        [&] (const MidiBinding& b) { return b.status == status && b.number == number; }),
                        bindings.end());
    }

    std::vector<const MidiBinding*> MidiMapping::find (int status, int number, bool& isLsb) const
    {
        std::vector<const MidiBinding*> found;
        isLsb = false;
        for (const auto& b : bindings)
            if (b.status == status && b.number == number)
                found.push_back (&b);
        if (found.empty() && (status & 0xF0) == 0xB0 && number >= 32 && number < 64)
            for (const auto& b : bindings)
                if (b.status == status && b.number == number - 32)
                    if (const auto* info = findMidiControl (b.control); info != nullptr && info->kind == MidiControlKind::absolute14)
                    {
                        found.push_back (&b);
                        isLsb = true;
                    }
        return found;
    }

    std::vector<const MidiBinding*> MidiMapping::findControl (const juce::String& control) const
    {
        std::vector<const MidiBinding*> found;
        for (const auto& b : bindings)
            if (b.control == control)
                found.push_back (&b);
        return found;
    }

    std::unique_ptr<juce::XmlElement> MidiMapping::toXml() const
    {
        auto xml = std::make_unique<juce::XmlElement> ("MIDIMAPPING");
        xml->setAttribute ("name", name);
        for (const auto& b : bindings)
        {
            auto* e = xml->createNewChildElement ("BINDING");
            e->setAttribute ("status", b.status);
            e->setAttribute ("number", b.number);
            e->setAttribute ("control", b.control);
            e->setAttribute ("encoding", (int) b.encoding);
        }
        return xml;
    }

    MidiMapping MidiMapping::fromXml (const juce::XmlElement& xml)
    {
        MidiMapping m;
        m.name = xml.getStringAttribute ("name");
        for (const auto* e : xml.getChildWithTagNameIterator ("BINDING"))
            if (findMidiControl (e->getStringAttribute ("control")) != nullptr)
                m.bind ({ e->getIntAttribute ("status"), e->getIntAttribute ("number"), e->getStringAttribute ("control"),
                          (RelativeEncoding) e->getIntAttribute ("encoding") });
        return m;
    }

    bool MidiMapping::save (const juce::File& file) const
    {
        file.getParentDirectory().createDirectory();
        return toXml()->writeTo (file);
    }

    MidiMapping MidiMapping::load (const juce::File& file)
    {
        if (const auto xml = juce::XmlDocument::parse (file))
            return fromXml (*xml);
        return {};
    }

    MidiMapping MidiMapping::ddjFlx10()
    {
        MidiMapping m;
        m.name = "Pioneer DDJ-FLX10";
        auto note = [&m] (int status, int number, const juce::String& control) { m.bind ({ status, number, control }); };
        auto cc = [&m] (int status, int number, const juce::String& control, RelativeEncoding e = RelativeEncoding::offset64)
        {
            m.bind ({ status, number, control, e });
        };

        for (int d = 0; d < 2; ++d)
        {
            const int n = 0x90 | d, c = 0xB0 | d, pads = 0x97 + 2 * d, shiftPads = 0x98 + 2 * d;
            const auto p = "deck" + juce::String (d + 1) + ".";
            note (n, 0x0B, p + "play");
            note (n, 0x0C, p + "cue");
            note (n, 0x48, p + "start");            // SHIFT + CUE
            note (n, 0x58, p + "sync");
            note (n, 0x5C, p + "master");           // SHIFT + BEAT SYNC
            note (n, 0x41, p + "pitchReset");       // TEMPO RESET
            note (n, 0x60, p + "range");            // SHIFT + TEMPO RESET
            note (n, 0x65, p + "keylock");          // KEY SYNC
            note (n, 0x35, p + "quantize");
            cc (c, 0x00, p + "pitch");              // TEMPO (MSB 0x00, LSB 0x20)
            note (n, 0x36, p + "jogTouch");
            cc (c, 0x22, p + "jogScratch");         // plateau, vinyl on
            cc (c, 0x23, p + "jogNudge");           // plateau, vinyl off
            cc (c, 0x21, p + "jogNudge");           // bord du jog
            cc (c, 0x1F, p + "jogSearch");          // SHIFT + jog
            note (n, 0x10, p + "loopIn");
            note (n, 0x11, p + "loopOut");
            note (n, 0x4C, p + "loopHalve");        // SHIFT + LOOP IN (1/2X)
            note (n, 0x4D, p + "loopDouble");       // SHIFT + LOOP OUT (2X)
            note (n, 0x14, p + "autoLoop");         // 4 BEAT / EXIT
            note (n, 0x50, p + "reloop");           // SHIFT + 4 BEAT / EXIT
            note (n, 0x5E, p + "jumpBack");         // 4 BEAT JUMP ◀
            note (n, 0x5F, p + "jumpForward");      // 4 BEAT JUMP ▶
            note (n, 0x0D, p + "partDrums");        // ACTIVE PART
            note (n, 0x0E, p + "partVocal");
            note (n, 0x0F, p + "partInst");
            for (int i = 0; i < 8; ++i)
            {
                const auto k = juce::String (i + 1);
                note (pads, 0x00 + i, p + "hotcue" + k);           // HOT CUE
                note (shiftPads, 0x00 + i, p + "hotcueDelete" + k);
                note (pads, 0x10 + i, p + "stempad" + k);          // PAD FX 1 : pads stems
                note (pads, 0x20 + i, p + "beatjump" + k);         // BEAT JUMP
                note (pads, 0x30 + i, p + "samplerpad" + k);       // SAMPLER (banque du deck)
                note (pads, 0x60 + i, p + "beatloop" + k);         // BEAT LOOP
            }

            const auto ch = "mixer.ch" + juce::String (d + 1) + ".";
            cc (c, 0x13, ch + "fader");
            cc (c, 0x04, ch + "trim");
            cc (c, 0x07, ch + "hi");
            cc (c, 0x0B, ch + "mid");
            cc (c, 0x0F, ch + "low");
            note (n, 0x54, ch + "cue");
            cc (0xB6, 0x17 + d, ch + "filter");    // COLOR (CH 1 / CH 2)
        }

        cc (0xB6, 0x1F, "mixer.crossfader");
        cc (0xB6, 0x0C, "mixer.cueMix");           // HEADPHONES MIX

        note (0x94, 0x47, "fx1.on");               // BEAT FX ON/OFF
        cc (0xB4, 0x02, "fx1.depth");              // LEVEL/DEPTH
        note (0x94, 0x4A, "fx1.beatsDown");        // BEAT ◀
        note (0x94, 0x4B, "fx1.beatsUp");          // BEAT ▶
        note (0x94, 0x10, "fx1.deckA");            // BEAT FX CH SELECT
        note (0x94, 0x11, "fx1.deckB");
        note (0x94, 0x12, "fx1.deckA");
        note (0x94, 0x13, "fx1.deckB");
        const char* types[] = { "Echo", "Echo", "Echo", "Reverb", "Reverb", "Crush", "Flanger", "Flanger",
                                "Phaser", "Roll", "Roll", "Roll", "Phaser", "Phaser" };
        for (int i = 0; i < 14; ++i)                // BEAT FX SELECT : 0x20 à 0x2D
            note (0x94, 0x20 + i, juce::String ("fx1.type") + types[i]);

        cc (0xB6, 0x40, "library.scroll", RelativeEncoding::twosComplement);   // BROWSE
        note (0x96, 0x46, "library.loadA");        // LOAD (Deck 1)
        note (0x96, 0x47, "library.loadB");        // LOAD (Deck 2)
        note (0x96, 0x48, "library.loadA");        // Deck 3 → A
        note (0x96, 0x49, "library.loadB");        // Deck 4 → B
        return m;
    }
}
