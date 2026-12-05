// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Settings/AppSettings.h"
#include "Core/BuildInfo.h"

namespace docdj
{
    namespace
    {
        constexpr const char* audioDeviceStateKey = "audioDeviceState";
    }

    juce::PropertiesFile::Options AppSettings::makeOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = build::productName;
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName = juce::String (".config/") + build::productName;
       #else
        options.folderName = build::productName;
       #endif
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        options.millisecondsBeforeSaving = -1;   // écriture seulement quand on appelle save()
        return options;
    }

    AppSettings::AppSettings()
        : properties (makeOptions())
    {
    }

    AppSettings::AppSettings (const juce::File& file)
        : properties (file, makeOptions())
    {
    }

    std::unique_ptr<juce::XmlElement> AppSettings::getAudioDeviceState() const
    {
        return properties.getXmlValue (audioDeviceStateKey);
    }

    void AppSettings::setAudioDeviceState (const juce::XmlElement* state)
    {
        if (state != nullptr)
            properties.setValue (audioDeviceStateKey, state);
        else
            properties.removeValue (audioDeviceStateKey);
    }

    bool AppSettings::save()
    {
        return properties.saveIfNeeded();
    }
}
