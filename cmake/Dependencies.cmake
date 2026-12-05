# DOC DJ STUDIO - dependances telechargees automatiquement, versions figees
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Pour utiliser une copie locale deja telechargee :
#   -DFETCHCONTENT_SOURCE_DIR_JUCE=/chemin/vers/JUCE
#   -DFETCHCONTENT_SOURCE_DIR_CATCH2=/chemin/vers/Catch2

include(FetchContent)

set(DOCDJ_JUCE_VERSION "9.0.6")
set(DOCDJ_CATCH2_VERSION "v3.16.1")

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        ${DOCDJ_JUCE_VERSION}
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE)
FetchContent_MakeAvailable(JUCE)

if (DOCDJ_BUILD_TESTS)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        ${DOCDJ_CATCH2_VERSION}
        GIT_SHALLOW    TRUE
        GIT_PROGRESS   TRUE)
    FetchContent_MakeAvailable(Catch2)
endif()
