// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <complex>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** Séparation d'un mélange en stems (hors du temps réel). Remplaçable : d'autres modèles
        pourront arriver sans toucher au reste. */
    class ISeparator
    {
    public:
        virtual ~ISeparator() = default;

        /** mix : stéréo à 44,1 kHz. Remplit vocals, drums et bass (stéréo, même longueur).
            progress (0 à 1) renvoie false pour annuler. Renvoie false si annulé ou en erreur. */
        virtual bool separate (const juce::AudioBuffer<float>& mix,
                               juce::AudioBuffer<float>& vocals,
                               juce::AudioBuffer<float>& drums,
                               juce::AudioBuffer<float>& bass,
                               const std::function<bool (float)>& progress,
                               juce::String& error) = 0;
    };

    /** Un modèle MDX-Net (KUIELab, Music Demixing Challenge 2021) au format ONNX. */
    struct MdxModel
    {
        const char* name;        // vocals, drums, bass
        const char* fileName;
        int fftSize;             // 6144, 4096 ou 16384
        const char* tailMd5;     // empreinte des 10 derniers Mo (vérification du téléchargement)
        juce::int64 size;        // taille exacte du fichier

        static constexpr int hop = 1024, bins = 2048, frames = 512;
        static constexpr float compensate = 1.035f;
        static constexpr double sampleRate = 44100.0;

        static const std::array<MdxModel, 3>& all();
        static juce::String downloadUrl (const MdxModel& model);
        /** Le fichier est-il complet et intact ? */
        static bool isValidFile (const MdxModel& model, const juce::File& file);
    };

    /** STFT et STFT inverse comme torch.stft / torch.istft (fenêtre de Hann, center=True). */
    class Stft
    {
    public:
        explicit Stft (int fftSize);
        /** signal (longueur n) → frames = n / hop + 1 trames de fftSize / 2 + 1 cases. */
        void forward (const float* signal, int length, std::vector<std::complex<float>>& spectrum, int& numFrames) const;
        /** Inverse, pour une sortie de longueur length. */
        void inverse (const std::vector<std::complex<float>>& spectrum, int numFrames, float* output, int length) const;
        int getNumBins() const noexcept { return size / 2 + 1; }

    private:
        int size;
        std::vector<float> window;
    };

    /** Séparation MDX-Net : 3 modèles (voix, batterie, basse) passés par ONNX Runtime,
        ouvert au premier usage depuis le dossier de l'application. */
    class MdxSeparator : public ISeparator
    {
    public:
        explicit MdxSeparator (juce::File modelFolder);
        ~MdxSeparator() override;

        /** Dossier de l'application → bibliothèque ONNX Runtime (vide si absente). */
        static juce::File findOnnxRuntime();

        bool separate (const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& vocals,
                       juce::AudioBuffer<float>& drums, juce::AudioBuffer<float>& bass,
                       const std::function<bool (float)>& progress, juce::String& error) override;

    protected:
        /** Passe un spectre [1, 4, 2048, 512] dans le modèle. Les tests le remplacent. */
        virtual bool runModel (const MdxModel& model, std::vector<float>& tensor, juce::String& error);

        /** Un modèle sur tout le mélange (découpé en tranches qui se recouvrent). */
        bool separateOne (const MdxModel& model, const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& out,
                          const std::function<bool (float)>& progress, juce::String& error);

    private:
        struct Runtime;
        juce::File modelFolder;
        std::unique_ptr<Runtime> runtime;
    };

    /** Change la fréquence d'un son stéréo (interpolation à fenêtre, hors du thread audio). */
    juce::AudioBuffer<float> resampleBuffer (const juce::AudioBuffer<float>& input, double fromRate, double toRate, int outputLength = -1);
}
