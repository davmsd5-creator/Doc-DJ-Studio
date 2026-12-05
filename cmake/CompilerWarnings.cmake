# DOC DJ STUDIO - options de compilation communes
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Les avertissements recommandes par JUCE sont ajoutes par
# juce::juce_recommended_warning_flags (voir CMakeLists.txt).

add_library(docdj_compiler_options INTERFACE)

if (MSVC)
    # Les sources sont en UTF-8 (textes francais avec accents).
    target_compile_options(docdj_compiler_options INTERFACE /utf-8)
endif()
