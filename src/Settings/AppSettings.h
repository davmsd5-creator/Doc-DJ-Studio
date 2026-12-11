// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace docdj
{
    /** Réglages gardés d'un lancement à l'autre, dans un fichier XML lisible :
        - macOS : ~/Library/Application Support/DOC DJ STUDIO/DOC DJ STUDIO.settings
        - Windows : %APPDATA%\DOC DJ STUDIO\DOC DJ STUDIO.settings

        Rien n'est écrit sur le disque avant l'appel à save().
        À utiliser depuis le thread de l'interface, jamais depuis le thread audio.
    */
    class AppSettings
    {
    public:
        /** Fichier de réglages habituel de l'application. */
        AppSettings();

        /** Fichier choisi (utilisé par les tests). */
        explicit AppSettings (const juce::File& file);

        /** Sortie audio choisie par l'utilisateur, ou nullptr si aucune n'a été enregistrée. */
        std::unique_ptr<juce::XmlElement> getAudioDeviceState() const;

        /** nullptr efface le choix enregistré. */
        void setAudioDeviceState (const juce::XmlElement* state);

        /** Autres réglages (sampler, MIDI…) : une valeur par nom. */
        juce::String getString (const juce::String& key, const juce::String& fallback = {}) const { return properties.getValue (key, fallback); }
        void setString (const juce::String& key, const juce::String& value) { properties.setValue (key, value); }

        /** Écrit le fichier s'il a changé. Renvoie false si l'écriture a échoué. */
        bool save();

        juce::File getFile() const { return properties.getFile(); }

    private:
        static juce::PropertiesFile::Options makeOptions();

        juce::PropertiesFile properties;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppSettings)
    };
}
