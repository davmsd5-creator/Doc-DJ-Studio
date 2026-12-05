// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace docdj
{
    /** File d'attente sans verrou, pour un seul écrivain et un seul lecteur.

        Elle transporte les commandes de l'interface (l'écrivain) vers le
        thread audio (le lecteur) :
        - push() et pop() ne prennent aucun verrou et n'allouent jamais de mémoire ;
        - si la file est pleine, push() renvoie false : la commande est refusée,
          jamais écrasée, et l'appelant le sait.

        Les éléments sont copiés tels quels : ils doivent être de simples données
        (pas de juce::String, pas de pointeur possédant de la mémoire).
    */
    template <typename T, std::size_t Capacity>
    class SpscQueue
    {
        static_assert (Capacity >= 2 && (Capacity & (Capacity - 1)) == 0,
                       "La capacité doit être une puissance de 2.");
        static_assert (std::is_trivially_copyable_v<T>,
                       "Les éléments doivent se copier sans allocation.");
        static_assert (std::atomic<std::size_t>::is_always_lock_free,
                       "Les compteurs doivent être sans verrou sur cette machine.");

    public:
        /** Écrivain uniquement. Renvoie false si la file est pleine. */
        bool push (const T& item) noexcept
        {
            const auto write = writeCount.load (std::memory_order_relaxed);

            if (write - readCount.load (std::memory_order_acquire) == Capacity)
                return false;

            slots[write & indexMask] = item;
            writeCount.store (write + 1, std::memory_order_release);
            return true;
        }

        /** Lecteur uniquement. Renvoie false si la file est vide. */
        bool pop (T& item) noexcept
        {
            const auto read = readCount.load (std::memory_order_relaxed);

            if (read == writeCount.load (std::memory_order_acquire))
                return false;

            item = slots[read & indexMask];
            readCount.store (read + 1, std::memory_order_release);
            return true;
        }

        static constexpr std::size_t capacity() noexcept { return Capacity; }

    private:
        static constexpr std::size_t indexMask = Capacity - 1;

        std::array<T, Capacity> slots {};

        // Compteurs qui ne font que monter (2^64 commandes avant de revenir à zéro).
        std::atomic<std::size_t> writeCount { 0 };
        std::atomic<std::size_t> readCount { 0 };
    };
}
