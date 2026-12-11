// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** Ce qu'une commande attend : un bouton, une valeur (7 ou 14 bits) ou un mouvement relatif (jog, encodeur). */
    enum class MidiControlKind { button, absolute, absolute14, relative };

    /** Une commande du logiciel qu'on peut piloter en MIDI (« deck1.play », « mixer.crossfader »…). */
    struct MidiControlInfo
    {
        juce::String id;
        juce::String label;   // en français, pour la fenêtre MIDI
        MidiControlKind kind = MidiControlKind::button;
    };

    /** Toutes les commandes pilotables, dans l'ordre de la fenêtre MIDI. */
    const std::vector<MidiControlInfo>& getMidiControls();
    const MidiControlInfo* findMidiControl (const juce::String& id);

    /** Codage d'une valeur relative : 64 ± n (jogs Pioneer) ou complément à 2 (1 à 63 / 127 à 65). */
    enum class RelativeEncoding : int { offset64 = 0, twosComplement = 1 };

    /** Un message MIDI relié à une commande. status contient le type et le canal (0x90 | canal, 0xB0 | canal). */
    struct MidiBinding
    {
        int status = 0x90;
        int number = 0;
        juce::String control;
        RelativeEncoding encoding = RelativeEncoding::offset64;

        bool isNote() const noexcept { return (status & 0xF0) == 0x90; }
        int channel() const noexcept { return status & 0x0F; }
        /** « Note 11 · canal 1 » / « CC 0 · canal 2 ». */
        juce::String describe() const;
    };

    /** Les liens MIDI → commandes (MIDI Learn, préréglages), enregistrés en XML. */
    class MidiMapping
    {
    public:
        std::vector<MidiBinding> bindings;
        juce::String name;

        /** Ajoute un lien ; le même message (et la même commande) n'est jamais lié deux fois. */
        void bind (const MidiBinding& binding);
        void unbindControl (const juce::String& control);
        void unbindMessage (int status, int number);

        /** Les liens d'un message reçu. Pour une commande 14 bits, le message LSB (n + 32) est aussi reconnu. */
        std::vector<const MidiBinding*> find (int status, int number, bool& isLsb) const;
        std::vector<const MidiBinding*> findControl (const juce::String& control) const;

        std::unique_ptr<juce::XmlElement> toXml() const;
        static MidiMapping fromXml (const juce::XmlElement& xml);
        bool save (const juce::File& file) const;
        static MidiMapping load (const juce::File& file);

        /** Préréglage du Pioneer DDJ-FLX10 (liste officielle des messages MIDI, version E1). */
        static MidiMapping ddjFlx10();
    };

    /** Valeur d'un mouvement relatif reçu. */
    inline int decodeRelative (int value, RelativeEncoding encoding) noexcept
    {
        return encoding == RelativeEncoding::offset64 ? value - 64 : (value < 64 ? value : value - 128);
    }
}
