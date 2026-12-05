# DOC DJ STUDIO - reglages propres a chaque systeme
# SPDX-License-Identifier: AGPL-3.0-or-later

if (MSVC)
    # Runtime C++ integre a l'executable : l'application demarre sans avoir
    # a installer le "Visual C++ Redistributable" sur le PC.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if (APPLE)
    # La CI compile un binaire universel (Apple Silicon + Intel) avec
    # -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64". En local, l'architecture
    # de la machine suffit.
    message(STATUS "DOC DJ STUDIO : macOS ${CMAKE_OSX_DEPLOYMENT_TARGET} minimum")
endif()
