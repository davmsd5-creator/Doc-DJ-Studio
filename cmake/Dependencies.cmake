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

# Key Lock (etape 10) : Signalsmith Stretch (licence MIT), qui apporte signalsmith-linear (MIT).
# Sans ses sous-modules (outils en ligne de commande inutiles ici).
FetchContent_Declare(signalsmith-stretch
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
    GIT_TAG        1.4.0
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES ""
    GIT_PROGRESS   TRUE)
FetchContent_MakeAvailable(signalsmith-stretch)

# Bibliotheque musicale (etape 12) : SQLite. Celle du systeme sous macOS et Linux ;
# sous Windows, winsqlite3, fournie avec Windows 10 et son SDK (rien a telecharger).
if (NOT WIN32)
    find_package(SQLite3 REQUIRED)
endif()

# Tags des morceaux (etape 12) : TagLib 2 (LGPL 2.1 / MPL 1.1), bibliotheque statique,
# sans zlib ni liaisons C. utfcpp arrive avec, en sous-module.
set(BUILD_BINDINGS OFF CACHE BOOL "" FORCE)
set(WITH_ZLIB OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(taglib
    GIT_REPOSITORY https://github.com/taglib/taglib.git
    GIT_TAG        v2.0.2
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE)
FetchContent_MakeAvailable(taglib)

# Stems (etapes 14 a 16) : pocketfft (BSD-3, en-tete seul) pour les STFT de toutes tailles...
FetchContent_Declare(pocketfft
    GIT_REPOSITORY https://github.com/mreineck/pocketfft.git
    GIT_TAG        cpp
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE)
FetchContent_MakeAvailable(pocketfft)

# ... et ONNX Runtime (MIT), binaires officiels. On ne s'y lie pas : la bibliotheque est
# copiee a cote de l'application et ouverte au moment de separer des stems. Si elle manque
# ou ne s'ouvre pas, le logiciel marche quand meme (sans stems) et le dit.
set(DOCDJ_ORT_VERSION "1.22.0")
if (APPLE)
    set(_docdj_ort_archive "onnxruntime-osx-universal2-${DOCDJ_ORT_VERSION}.tgz")
    set(DOCDJ_ORT_LIBRARIES "lib/libonnxruntime.${DOCDJ_ORT_VERSION}.dylib")
elseif (WIN32)
    set(_docdj_ort_archive "onnxruntime-win-x64-${DOCDJ_ORT_VERSION}.zip")
    set(DOCDJ_ORT_LIBRARIES "lib/onnxruntime.dll" "lib/onnxruntime_providers_shared.dll")
else()
    set(_docdj_ort_archive "onnxruntime-linux-x64-${DOCDJ_ORT_VERSION}.tgz")
    set(DOCDJ_ORT_LIBRARIES "lib/libonnxruntime.so.${DOCDJ_ORT_VERSION}")
endif()
FetchContent_Declare(onnxruntime
    URL https://github.com/microsoft/onnxruntime/releases/download/v${DOCDJ_ORT_VERSION}/${_docdj_ort_archive})
FetchContent_MakeAvailable(onnxruntime)

# Copie ONNX Runtime a cote d'un executable (dans Contents/Frameworks pour une app macOS).
function(docdj_copy_onnxruntime target)
    foreach(library ${DOCDJ_ORT_LIBRARIES})
        if (APPLE AND ARGV1 STREQUAL "BUNDLE")
            # La bibliotheque doit etre signee (ad hoc) avant que Xcode signe l'application.
            get_filename_component(_docdj_name "${library}" NAME)
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Frameworks"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${onnxruntime_SOURCE_DIR}/${library}"
                        "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Frameworks/"
                COMMAND codesign --force --sign - "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Frameworks/${_docdj_name}")
        else()
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${onnxruntime_SOURCE_DIR}/${library}" "$<TARGET_FILE_DIR:${target}>/")
        endif()
    endforeach()
endfunction()
