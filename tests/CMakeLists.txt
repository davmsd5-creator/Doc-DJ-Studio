# DOC DJ STUDIO - tests automatiques
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Les tests tournent sans fenetre ni carte son : ils verifient la logique
# (constantes, version, disposition de l'ecran) et le son produit par le
# moteur audio, calcule hors ligne et verifie echantillon par echantillon.

juce_add_console_app(DocDJTests
    PRODUCT_NAME "DocDJTests")

target_sources(DocDJTests PRIVATE
    unit/AllocationCounter.cpp
    unit/CoreTests.cpp
    unit/LayoutTests.cpp
    unit/AudioTests.cpp
    unit/SettingsTests.cpp
    unit/DecoderTests.cpp
    unit/DeckTests.cpp
    unit/DeckPlayerTests.cpp
    unit/MixerTests.cpp
    unit/TempoSyncTests.cpp
    unit/AnalysisTests.cpp
    unit/LibraryTests.cpp
    unit/StemsTests.cpp
    unit/EffectsTests.cpp
    unit/MidiTests.cpp
    unit/StabilityTests.cpp
    unit/V11Tests.cpp)

# Fichiers audio de test (petits, generes pour l'occasion : voir data/README.md).
target_compile_definitions(DocDJTests PRIVATE
    DOCDJ_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

target_link_libraries(DocDJTests PRIVATE
    DocDJShared
    Catch2::Catch2WithMain)

docdj_copy_onnxruntime(DocDJTests)

add_test(NAME DocDJTests COMMAND DocDJTests)
