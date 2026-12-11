// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <algorithm>
#include <memory>
#include <vector>

#include "AudioEngine/AudioRenderer.h"
#include "StemsEngine/StemSet.h"

namespace docdj
{
    /** Remet les morceaux au thread audio, et ne les libère que lorsqu'il ne les lit plus.

        Le thread audio ne reçoit qu'un pointeur : il ne libère jamais de mémoire.
        L'interface garde le morceau en vie ; quand un deck change de morceau, l'ancien
        attend ici que le thread audio ait appliqué le changement (numéro de remise),
        puis il est libéré sur le thread de l'interface.

        À utiliser depuis le thread de l'interface.
    */
    class TrackHandOff
    {
    public:
        explicit TrackHandOff (AudioRenderer& renderer);

        /** Le deck doit jouer ce morceau (nullptr : plus de morceau). */
        void setTrack (int deck, std::shared_ptr<const LoadedTrack> track);

        /** À appeler régulièrement : renvoie ce qui n'a pas pu partir (file pleine)
            et libère les morceaux que le thread audio ne lit plus. */
        void update();

        /** Morceau confié au thread audio pour ce deck, et son numéro de remise. */
        const std::shared_ptr<const LoadedTrack>& getTrack (int deck) const noexcept;
        std::uint64_t getNumber (int deck) const noexcept;

        /** Morceaux remplacés qui attendent encore d'être libérés. */
        size_t getNumWaitingForRelease() const noexcept { return retired.size(); }

        /** À la fermeture de l'application, une fois la sortie audio fermée pour de bon :
            libère tout ce qui attend. (Une sortie seulement arrêtée peut redémarrer et lire
            encore des commandes en attente : il ne faut pas l'utiliser dans ce cas.) */
        void releaseAllAtShutdown();

    private:
        bool trySend (int deck);

        struct Slot
        {
            std::shared_ptr<const LoadedTrack> wanted;   // ce que l'interface demande
            std::shared_ptr<const LoadedTrack> sent;     // ce qui a été confié au thread audio
            std::uint64_t number = 0;
            bool waitingToBeSent = false;
        };

        struct Retired
        {
            std::shared_ptr<const LoadedTrack> track;
            std::uint64_t replacedBy = 0;
        };

        AudioRenderer& renderer;
        std::array<Slot, kMaxDecks> slots;
        std::vector<Retired> retired;
        std::uint64_t lastNumber = 0;
    };

    /** Comme TrackHandOff, pour les objets remis au thread audio après coup (stems d'un deck,
        sons du sampler) : un objet n'est libéré qu'une fois que le thread audio ne le lit plus.
        Tous partagent la même numérotation (AudioRenderer::nextObjectNumber). Thread de l'interface. */
    template <typename Object, int NumSlots>
    class ObjectHandOff
    {
    public:
        ObjectHandOff (AudioRenderer& r, AudioCommand::Type t) : renderer (r), type (t) {}

        void set (int slot, std::shared_ptr<const Object> object)
        {
            auto& s = slots[(size_t) slot];
            s.wanted = std::move (object);
            s.waiting = true;
            trySend (slot);
        }

        void update()
        {
            for (int slot = 0; slot < NumSlots; ++slot)
                trySend (slot);
            const auto applied = renderer.getAppliedObjectNumber();
            retired.erase (std::remove_if (retired.begin(), retired.end(),
                                           [applied] (const Retired& r) { return r.replacedBy <= applied; }),
                           retired.end());
        }

        const std::shared_ptr<const Object>& get (int slot) const noexcept { return slots[(size_t) slot].sent; }
        void releaseAllAtShutdown() { retired.clear(); slots = {}; }

    private:
        struct Slot
        {
            std::shared_ptr<const Object> wanted, sent;
            bool waiting = false;
        };
        struct Retired
        {
            std::shared_ptr<const Object> object;
            std::uint64_t replacedBy = 0;
        };

        bool trySend (int slot)
        {
            auto& s = slots[(size_t) slot];
            if (! s.waiting)
                return true;
            const auto number = renderer.nextObjectNumber();
            auto command = AudioCommand::forDeck (type, slot, 0.0, 0.0, number);
            command.track = s.wanted.get();
            if (! renderer.post (command))
                return false;
            if (s.sent != nullptr && s.sent != s.wanted)
                retired.push_back ({ std::move (s.sent), number });
            s.sent = s.wanted;
            s.waiting = false;
            return true;
        }

        AudioRenderer& renderer;
        const AudioCommand::Type type;
        std::array<Slot, (size_t) NumSlots> slots;
        std::vector<Retired> retired;
    };

    using StemsHandOff = ObjectHandOff<StemSet, kMaxDecks>;
    using SampleHandOff = ObjectHandOff<SampleSound, SamplerBank::numSlots>;
}
