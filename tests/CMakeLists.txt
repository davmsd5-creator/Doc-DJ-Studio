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
    unit/SettingsTests.cpp)

target_link_libraries(DocDJTests PRIVATE
    DocDJShared
    Catch2::Catch2WithMain)

add_test(NAME DocDJTests COMMAND DocDJTests)
