// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <functional>
#include <map>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace docdj
{
    /** Lecture d'un fichier de poids PyTorch (.ckpt : archive zip + pickle d'un dictionnaire de
        tenseurs float32). Sans PyTorch : seule la petite partie du format pickle utilisée par
        torch.save pour un state_dict est comprise. */
    class TorchCheckpoint
    {
    public:
        struct Tensor
        {
            std::vector<int> shape;
            std::vector<float> data;
            size_t size() const noexcept { return data.size(); }
        };

        bool load (const juce::File& file, juce::String& error);
        const Tensor* find (const juce::String& name) const;
        const std::map<juce::String, Tensor>& getTensors() const noexcept { return tensors; }

    private:
        std::map<juce::String, Tensor> tensors;
    };

    /** BS-RoFormer (Band-Split RoPE Transformer, Lu et al. 2023), poids « viperx » (SDR voix 12,97 sur
        MUSDB18) publiés pour Ultimate Vocal Remover. Calcul écrit en C++ (pas de PyTorch) :
        STFT 2048 / 441, 62 bandes, 12 couches (attention en temps puis en fréquence, 8 têtes,
        positions rotatives), masque complexe, STFT inverse. Tranches de 8 s recouvertes de moitié,
        avec fondus, comme le code de référence (ZFTurbo, licence MIT).

        Lourd : ≈ 9 téraflops par tranche. Les multiplications de matrices passent par
        Accelerate (macOS : coprocesseur matriciel) ou BLAS quand ils sont là, sinon par un calcul
        maison multi-cœurs. Thread de fond uniquement. */
    class BsRoformer
    {
    public:
        static constexpr int sampleRate = 44100, fftSize = 2048, hop = 441, chunkSize = 352800;
        static constexpr int frames = chunkSize / hop + 1, bins = fftSize / 2 + 1;
        static constexpr int dim = 512, depth = 12, heads = 8, dimHead = 64, numBands = 62;

        BsRoformer();
        ~BsRoformer();

        /** Lit les poids (≈ 640 Mo). */
        bool load (const juce::File& checkpoint, juce::String& error);
        bool isLoaded() const noexcept { return loaded; }

        /** Une tranche de chunkSize échantillons stéréo → voix (stéréo, même longueur). */
        void processChunk (const float* left, const float* right, float* vocalLeft, float* vocalRight);

        /** Tout un mélange (stéréo, 44,1 kHz) → voix. progress (0 à 1) renvoie false pour annuler. */
        bool separate (const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& vocals,
                       const std::function<bool (float)>& progress);

        /** Étapes intermédiaires (vérification contre le code de référence). */
        std::function<void (const char* name, const std::vector<float>& values)> onIntermediate;

        /** Le calcul matriciel utilisé : « Accelerate », « BLAS » ou « interne ». */
        static const char* getMatrixBackend() noexcept;

    private:
        struct Weights;
        struct Work;

        bool loaded = false;
        std::unique_ptr<Weights> weights;
        std::unique_ptr<Work> work;
    };
}
