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

    /** Un modèle MDX-Net au format ONNX (téléchargé depuis la bibliothèque publique d'Ultimate
        Vocal Remover, sur GitHub). */
    struct MdxModel
    {
        const char* name;        // voc_ft, kim_vocal_2, drums, bass
        const char* fileName;
        int fftSize;             // taille de la STFT
        int bins;                // cases de fréquence données au modèle (dim_f)
        int frames;              // trames par tranche (dim_t)
        float compensate;        // gain de sortie du modèle
        const char* tailMd5;     // empreinte des 10 derniers Mo (vérification du téléchargement)
        juce::int64 size;        // taille exacte du fichier

        static constexpr int hop = 1024;
        static constexpr double sampleRate = 44100.0;

        static const std::vector<MdxModel>& all();
        static const MdxModel& get (const juce::String& name);
        static juce::String downloadUrl (const MdxModel& model);

        /** Le fichier est-il complet et intact ? */
        static bool isValidFile (const MdxModel& model, const juce::File& file);
    };

    /** STFT et STFT inverse comme torch.stft / torch.istft (fenêtre de Hann, center=True). */
    class Stft
    {
    public:
        explicit Stft (int fftSize, int hopSize = MdxModel::hop);

        /** signal (longueur n) → frames = n / hop + 1 trames de fftSize / 2 + 1 cases. */
        void forward (const float* signal, int length, std::vector<std::complex<float>>& spectrum, int& numFrames) const;

        /** Inverse, pour une sortie de longueur length. */
        void inverse (const std::vector<std::complex<float>>& spectrum, int numFrames, float* output, int length) const;

        int getNumBins() const noexcept { return size / 2 + 1; }
        int getHop() const noexcept { return hop; }

    private:
        int size, hop;
        std::vector<float> window;
    };

    /** Séparation MDX-Net, qualité « v2 » (mesurée sur un banc d'essai avec voix et instruments
        connus, voir docs/STEMS.md) :
        1. voix : deux modèles (UVR-MDX-NET Voc FT et Kim Vocal 2), chacun passé en tranches qui se
           recouvrent de moitié (fondu de Hann) et « débruité » (moyenne de f(x) et de −f(−x)) ;
           case par case du spectre, on garde l'estimation la plus faible des deux : moins
           d'instruments qui fuient dans la voix ;
        2. instrumental = mélange − voix ;
        3. batterie et basse : modèles KUIELab passés sur l'instrumental (pas de voix qui fuit dedans).
        ONNX Runtime est ouvert au premier usage, un seul modèle en mémoire à la fois. */
    class MdxSeparator : public ISeparator
    {
    public:
        explicit MdxSeparator (juce::File modelFolder);
        ~MdxSeparator() override;

        /** Version des stems produits (le cache est refait quand elle change) : 2 = qualité rapide (MDX),
            3 = qualité maximale (BS-RoFormer pour la voix). */
        static constexpr int version = 2, maximumVersion = 3;

        /** Qualité maximale : la voix vient du modèle BS-RoFormer (bien moins de fuites, ≈ 10 fois plus long). */
        void setMaximumQuality (bool shouldUseRoformer) noexcept { maximumQuality = shouldUseRoformer; }

        /** Fichiers de modèles nécessaires (nom, taille, empreinte des 10 derniers Mo). */
        struct ModelFile
        {
            juce::String fileName;
            juce::int64 size;
            juce::String tailMd5;
        };
        static std::vector<ModelFile> getRequiredFiles (bool maximumQuality);
        static bool isValidFile (const ModelFile& model, const juce::File& file);
        static juce::String downloadUrl (const juce::String& fileName);

        /** Dossier de l'application → bibliothèque ONNX Runtime (vide si absente). */
        static juce::File findOnnxRuntime();

        bool separate (const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& vocals,
                       juce::AudioBuffer<float>& drums, juce::AudioBuffer<float>& bass,
                       const std::function<bool (float)>& progress, juce::String& error) override;

        /** Case par case du spectre (STFT 2048), l'estimation la plus faible de a et b. */
        static juce::AudioBuffer<float> minSpectrum (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b);

    protected:
        /** Passe un spectre [1, 4, bins, frames] dans le modèle. Les tests le remplacent. */
        virtual bool runModel (const MdxModel& model, std::vector<float>& tensor, juce::String& error);

        /** Un modèle sur tout le mélange : tranches recouvertes de moitié, fondu de Hann, débruitage. */
        bool separateOne (const MdxModel& model, const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& out,
                          const std::function<bool (float)>& progress, juce::String& error, bool denoise = true);

    private:
        struct Runtime;
        void releaseSession();
        juce::File modelFolder;
        std::unique_ptr<Runtime> runtime;
        std::unique_ptr<class BsRoformer> roformer;
        bool maximumQuality = false;
    };

    /** Change la fréquence d'un son stéréo (interpolation à fenêtre, hors du thread audio). */
    juce::AudioBuffer<float> resampleBuffer (const juce::AudioBuffer<float>& input, double fromRate, double toRate, int outputLength = -1);
}
