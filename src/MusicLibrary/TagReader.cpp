// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "MusicLibrary/TagReader.h"

JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wshadow", "-Wsign-conversion", "-Wconversion", "-Wunused-parameter")
JUCE_BEGIN_IGNORE_WARNINGS_MSVC (4244 4267 4100 4251)
#include <fileref.h>
#include <tag.h>
#include <tpropertymap.h>
JUCE_END_IGNORE_WARNINGS_MSVC
JUCE_END_IGNORE_WARNINGS_GCC_LIKE

namespace docdj
{
    namespace
    {
        juce::String toJuce (const TagLib::String& s)
        {
            return juce::String::fromUTF8 (s.toCString (true)).trim();
        }
    }

    TrackTags readTags (const juce::File& file)
    {
        TrackTags tags;
        tags.title = file.getFileNameWithoutExtension();

        try
        {
           #if JUCE_WINDOWS
            TagLib::FileRef ref (file.getFullPathName().toWideCharPointer(), true, TagLib::AudioProperties::Fast);
           #else
            TagLib::FileRef ref (file.getFullPathName().toRawUTF8(), true, TagLib::AudioProperties::Fast);
           #endif
            if (ref.isNull())
                return tags;

            if (const auto* tag = ref.tag())
            {
                if (const auto title = toJuce (tag->title()); title.isNotEmpty())
                    tags.title = title;
                tags.artist = toJuce (tag->artist());
                tags.album = toJuce (tag->album());
                tags.genre = toJuce (tag->genre());
            }

            if (const auto* properties = ref.audioProperties())
                tags.durationSeconds = properties->lengthInMilliseconds() / 1000.0;

            const auto map = ref.properties();
            if (const auto bpm = map.find ("BPM"); bpm != map.end() && ! bpm->second.isEmpty())
                tags.bpm = toJuce (bpm->second.front()).replaceCharacter (',', '.').getDoubleValue();
            if (const auto key = map.find ("INITIALKEY"); key != map.end() && ! key->second.isEmpty())
                tags.key = toJuce (key->second.front());
        }
        catch (...)
        {
        }
        return tags;
    }
}
