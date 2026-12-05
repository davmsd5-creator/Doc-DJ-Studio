// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <cstddef>

namespace docdj::test
{
    /** Compte les allocations mémoire faites par le thread courant pendant sa durée de vie.

        Sert à vérifier la règle n° 1 du thread audio : le rendu n'alloue jamais
        de mémoire. Ne fonctionne que dans le programme de tests, qui remplace
        operator new (voir AllocationCounter.cpp).
    */
    class ScopedAllocationCounter
    {
    public:
        ScopedAllocationCounter() noexcept;
        ~ScopedAllocationCounter() noexcept;

        std::size_t count() const noexcept;

        ScopedAllocationCounter (const ScopedAllocationCounter&) = delete;
        ScopedAllocationCounter& operator= (const ScopedAllocationCounter&) = delete;

    private:
        std::size_t countAtStart = 0;
    };
}
