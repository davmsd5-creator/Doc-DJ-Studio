# DOC DJ STUDIO, logiciel DJ personnel
# Copyright (C) 2026 DOC ART
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Projet principal. Jalon 1 : une application qui se compile et ouvre son
# interface sur macOS et Windows, sans aucune fausse commande.

cmake_minimum_required(VERSION 3.22)

# Version minimale de macOS (sans effet sur Windows). JUCE 9 et Xcode 27
# ne descendent plus en dessous de macOS 12. A definir avant project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Version minimale de macOS")

project(DocDJStudio
    VERSION 0.1.0
    DESCRIPTION "DOC DJ STUDIO, logiciel DJ personnel"
    HOMEPAGE_URL "https://github.com/davmsd5-creator/Doc-DJ-Studio"
    LANGUAGES C CXX)

set(DOCDJ_PRODUCT_NAME "DOC DJ STUDIO")
set(DOCDJ_COMPANY_NAME "DOC ART")
set(DOCDJ_BUNDLE_ID "com.docart.docdjstudio")
set(DOCDJ_MILESTONE "Jalon 1")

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
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/DocLookAndFeel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/MainLayout.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/PlaceholderPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/TopBar.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/StatusBar.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/AboutComponent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/UserInterface/MainComponent.cpp)

target_include_directories(DocDJShared INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}/generated)

target_compile_definitions(DocDJShared INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(DocDJShared INTERFACE
    juce::juce_gui_basics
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
    src/App/MainWindow.cpp)

target_link_libraries(DocDJStudio PRIVATE DocDJShared)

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
