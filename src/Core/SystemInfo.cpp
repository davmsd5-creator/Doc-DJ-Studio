// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Core/SystemInfo.h"
#include "Core/Text.h"

namespace docdj::system
{
    juce::String operatingSystemName()
    {
        return juce::SystemStats::getOperatingSystemName();
    }

    juce::String processorArchitecture()
    {
       #if defined (__aarch64__) || defined (_M_ARM64)
        #if JUCE_MAC
         return fr ("Apple Silicon (arm64)");
        #else
         return fr ("ARM 64 bits");
        #endif
       #elif defined (__x86_64__) || defined (_M_X64)
        return fr ("Intel/AMD 64 bits");
       #else
        return fr ("Architecture non reconnue");
       #endif
    }

    juce::String summary()
    {
        return operatingSystemName() + fr (" · ") + processorArchitecture();
    }
}
