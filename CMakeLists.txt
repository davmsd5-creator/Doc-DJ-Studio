# DOC DJ STUDIO, logiciel DJ personnel
# Copyright (C) 2026 DOC ART
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Projet principal : logiciel DJ pour macOS et Windows, construit etape par
# etape (voir docs/ROADMAP.md).

cmake_minimum_required(VERSION 3.24)

# Version minimale de macOS (sans effet sur Windows). JUCE 9 et Xcode 27
# ne descendent plus en dessous de macOS 12. A definir avant project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Version minimale de macOS")

project(DocDJStudio
    VERSION 1.0.0
    DESCRIPTION "DOC DJ STUDIO, logiciel DJ personnel"
    HOMEPAGE_URL "https://github.com/davmsd5-creator/Doc-DJ-Studio"
    LANGUAGES C CXX)

set(DOCDJ_PRODUCT_NAME "DOC DJ STUDIO")
set(DOCDJ_COMPANY_NAME "DOC ART")
set(DOCDJ_BUNDLE_ID "com.docart.docdjstudio")
set(DOCDJ_MILESTONE "Version 1.0")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(DOCDJ_BUILD_TESTS "Compiler les tests automatiques" ON)

include(cmake/Platform.cmake)
include(cmake/CompilerWarnings.cmake)
include(cmake/Dependencies.cmake)

# Informations de version, generees a partir de src/Core/BuildInfo.h.in.
configure_file(src/Core/BuildInfo.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/generated/Core/BuildInfo.h
               @ONLY)

# ---------------------------------------------------------------------------
# Code partage entre l'application et les tests.
# Bibliotheque INTERFACE : chaque executable compile ces sources et les
# modules JUCE une seule fois, ce qui evite les symboles JUCE en double.
# ---------------------------------------------------------------------------
add_library(DocDJShared INTERFACE)

target_sources(DocDJShared INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Core/SystemInfo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Core/Formatting.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/AudioEngine/TestToneGenerator.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/AudioEngine/AudioRenderer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/AudioEngine/AudioStatus.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/AudioEngine/AudioEngine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/AudioEngine/TrackHandOff.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/BPMEngine/BpmMath.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MasterClock/MasterClock.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/TrackAnalyzer/TrackAnalyzer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/TrackAnalyzer/AnalysisService.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MusicLibrary/TagReader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MusicLibrary/MusicLibrary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MusicLibrary/LibraryScanner.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/StemsEngine/DrumSplitter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/StemsEngine/Roformer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/StemsEngine/StemSeparator.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/StemsEngine/StemsService.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/EffectsEngine/BeatFx.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/EffectsEngine/SamplerBank.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/EffectsEngine/SampleLibrary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MIDIManager/MidiMapping.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MIDIManager/MidiManager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/DeckEngine/DeckPlayer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Mixer/MixerParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Mixer/ChannelStrip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Mixer/Mixer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Settings/AppSettings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/DeckManager/LoadedTrack.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/DeckManager/Waveform.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/DeckManager/TrackDecoder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/DeckManager/TrackLoadingService.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/DeckManager/Deck.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/DeckManager/DeckManager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/DocLookAndFeel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/MainLayout.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/PlaceholderPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/TopBar.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/StatusBar.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/AboutComponent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/FrenchTranslations.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/AudioSettingsComponent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/DeckComponent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/TransportButton.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/MixerComponent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/WaveformView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/JogWheel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/BpmPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/LibraryComponent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/StemsPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/EffectsPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/PerformancePanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/SampleBankPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/SidePanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/KeyboardShortcuts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/MidiComponent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/MainComponent.cpp)

target_include_directories(DocDJShared INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}/generated)

target_compile_definitions(DocDJShared INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    TAGLIB_STATIC)

# TagLib ne donne ses dossiers d'en-tetes qu'a l'installation : on les ajoute ici.
target_include_directories(DocDJShared INTERFACE
    ${taglib_SOURCE_DIR}/taglib
    ${taglib_SOURCE_DIR}/taglib/toolkit
    ${pocketfft_SOURCE_DIR}
    ${onnxruntime_SOURCE_DIR}/include)

if (WIN32)
    target_link_libraries(DocDJShared INTERFACE winsqlite3)
else()
    target_link_libraries(DocDJShared INTERFACE SQLite::SQLite3)
endif()

# Calculs du modèle de voix : boucles sans branche, vectorisées (GCC demande -fno-trapping-math).
if (NOT MSVC)
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/StemsEngine/Roformer.cpp
        PROPERTIES COMPILE_OPTIONS "-fno-trapping-math;-fno-math-errno")
endif()

# Calcul matriciel du modèle de voix BS-RoFormer : Accelerate sur macOS (coprocesseur matriciel
# des puces Apple), BLAS s'il est installé ailleurs (Linux), sinon le calcul maison (Windows).
if (APPLE)
    target_compile_definitions(DocDJShared INTERFACE DOCDJ_USE_ACCELERATE=1 ACCELERATE_NEW_LAPACK=1)
    target_link_libraries(DocDJShared INTERFACE "-framework Accelerate")
elseif (NOT WIN32)
    find_package(BLAS QUIET)
    find_path(DOCDJ_CBLAS_INCLUDE cblas.h PATH_SUFFIXES openblas)
    if (BLAS_FOUND AND DOCDJ_CBLAS_INCLUDE)
        target_compile_definitions(DocDJShared INTERFACE DOCDJ_HAS_CBLAS=1)
        target_include_directories(DocDJShared INTERFACE ${DOCDJ_CBLAS_INCLUDE})
        target_link_libraries(DocDJShared INTERFACE ${BLAS_LIBRARIES})
    endif()
endif()

# juce_audio_utils apporte aussi juce_audio_devices (sorties audio), juce_audio_basics
# et juce_data_structures (fichier de reglages).
target_link_libraries(DocDJShared INTERFACE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_cryptography
    signalsmith-stretch
    tag
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
    docdj_compiler_options)

# ---------------------------------------------------------------------------
# Application DOC DJ STUDIO
# ---------------------------------------------------------------------------
juce_add_gui_app(DocDJStudio
    PRODUCT_NAME "${DOCDJ_PRODUCT_NAME}"
    COMPANY_NAME "${DOCDJ_COMPANY_NAME}"
    BUNDLE_ID "${DOCDJ_BUNDLE_ID}"
    VERSION "${PROJECT_VERSION}"
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(DocDJStudio PRIVATE
    src/App/Main.cpp
    src/App/MainWindow.cpp
    src/App/DeckAudioLink.cpp
    src/App/LibraryDeckLink.cpp
    src/App/StemsDeckLink.cpp)

target_link_libraries(DocDJStudio PRIVATE DocDJShared)

# ONNX Runtime (stems) a cote de l'application : dans Contents/Frameworks sur macOS.
if (APPLE)
    docdj_copy_onnxruntime(DocDJStudio BUNDLE)
else()
    docdj_copy_onnxruntime(DocDJStudio)
endif()

if (CMAKE_GENERATOR STREQUAL "Xcode")
    # Signature locale (ad hoc) : aucun compte developpeur Apple n'est necessaire.
    set_target_properties(DocDJStudio PROPERTIES
        XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "-"
        XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "")
endif()

# ---------------------------------------------------------------------------
# Tests automatiques
# ---------------------------------------------------------------------------
if (DOCDJ_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
