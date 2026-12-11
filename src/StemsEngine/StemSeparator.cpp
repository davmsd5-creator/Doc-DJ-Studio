// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "StemsEngine/StemSeparator.h"

#include "StemsEngine/Roformer.h"

#include <juce_cryptography/juce_cryptography.h>

#include <array>
#include <cmath>

JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wshadow", "-Wsign-conversion", "-Wconversion", "-Wunused-parameter", "-Wold-style-cast")
JUCE_BEGIN_IGNORE_WARNINGS_MSVC (4244 4267 4100 4456 4458)
#include <pocketfft_hdronly.h>
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>
JUCE_END_IGNORE_WARNINGS_MSVC
JUCE_END_IGNORE_WARNINGS_GCC_LIKE

namespace docdj
{
    // ------------------------------------------------------------------ modèles

    const std::vector<MdxModel>& MdxModel::all()
    {
        // Paramètres de chaque modèle : ceux d'Ultimate Vocal Remover (model_data.json).
        static const std::vector<MdxModel> models {
            { "voc_ft",      "UVR-MDX-NET-Voc_FT.onnx", 7680, 3072, 256, 1.021f, "77d07b2667ddf05b9e3175941b4454a0", 66762490 },
            { "kim_vocal_2", "Kim_Vocal_2.onnx",        7680, 3072, 256, 1.009f, "970b3f9492014d18fefeedfe4773cb42", 66759214 },
            { "drums",       "kuielab_a_drums.onnx",    4096, 2048, 512, 1.035f, "dc41ede5961d50f277eb846db17f5319", 29703204 },
            { "bass",        "kuielab_a_bass.onnx",    16384, 2048, 512, 1.035f, "6703e39f36f18aa7855ee1047765621d", 29703204 },
        };
        return models;
    }

    const MdxModel& MdxModel::get (const juce::String& name)
    {
        for (const auto& model : all())
            if (name == model.name)
                return model;
        jassertfalse;
        return all().front();
    }

    juce::String MdxModel::downloadUrl (const MdxModel& model)
    {
        return juce::String ("https://github.com/TRvlvr/model_repo/releases/download/all_public_uvr_models/") + model.fileName;
    }

    bool MdxModel::isValidFile (const MdxModel& model, const juce::File& file)
    {
        if (file.getSize() != model.size)
            return false;
        juce::FileInputStream in (file);
        if (! in.openedOk() || ! in.setPosition (model.size - 10000 * 1024))
            return false;
        juce::MemoryBlock tail;
        in.readIntoMemoryBlock (tail, 10000 * 1024);
        return juce::MD5 (tail).toHexString() == model.tailMd5;
    }

    // ------------------------------------------------------------------ STFT

    Stft::Stft (int fftSize, int hopSize) : size (fftSize), hop (hopSize), window ((size_t) fftSize)
    {
        for (int i = 0; i < size; ++i)   // Hann « périodique », comme torch.hann_window
            window[(size_t) i] = 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::twoPi * i / size);
    }

    void Stft::forward (const float* signal, int length, std::vector<std::complex<float>>& spectrum, int& numFrames) const
    {
        const auto half = size / 2;
        numFrames = length / hop + 1;
        const auto bins = getNumBins();
        spectrum.assign ((size_t) bins * (size_t) numFrames, {});

        // Bord en miroir (reflect), comme center=True.
        auto at = [&] (int i)
        {
            while (i < 0 || i >= length)
                i = i < 0 ? -i : 2 * (length - 1) - i;
            return signal[i];
        };

        std::vector<float> frame ((size_t) size);
        std::vector<std::complex<float>> out ((size_t) bins);
        const pocketfft::shape_t shape { (size_t) size };
        const pocketfft::stride_t strideIn { sizeof (float) }, strideOut { sizeof (std::complex<float>) };

        for (int t = 0; t < numFrames; ++t)
        {
            const auto start = t * hop - half;
            for (int i = 0; i < size; ++i)
                frame[(size_t) i] = at (start + i) * window[(size_t) i];
            pocketfft::r2c (shape, strideIn, strideOut, 0, pocketfft::FORWARD, frame.data(), out.data(), 1.0f);
            for (int k = 0; k < bins; ++k)
                spectrum[(size_t) k * (size_t) numFrames + (size_t) t] = out[(size_t) k];
        }
    }

    void Stft::inverse (const std::vector<std::complex<float>>& spectrum, int numFrames, float* output, int length) const
    {
        const auto half = size / 2;
        const auto bins = getNumBins();
        const auto total = size + hop * (numFrames - 1);
        std::vector<float> sum ((size_t) total, 0.0f), weight ((size_t) total, 0.0f), frame ((size_t) size);
        std::vector<std::complex<float>> in ((size_t) bins);
        const pocketfft::shape_t shape { (size_t) size };
        const pocketfft::stride_t strideIn { sizeof (std::complex<float>) }, strideOut { sizeof (float) };

        for (int t = 0; t < numFrames; ++t)
        {
            for (int k = 0; k < bins; ++k)
                in[(size_t) k] = spectrum[(size_t) k * (size_t) numFrames + (size_t) t];
            pocketfft::c2r (shape, strideIn, strideOut, 0, pocketfft::BACKWARD, in.data(), frame.data(), 1.0f / (float) size);
            const auto start = t * hop;
            for (int i = 0; i < size; ++i)
            {
                sum[(size_t) (start + i)] += frame[(size_t) i] * window[(size_t) i];
                weight[(size_t) (start + i)] += window[(size_t) i] * window[(size_t) i];
            }
        }
        for (int i = 0; i < length; ++i)
        {
            const auto j = (size_t) (i + half);
            output[i] = j < sum.size() && weight[j] > 1.0e-8f ? sum[j] / weight[j] : 0.0f;
        }
    }

    // ------------------------------------------------------------------ ONNX Runtime

    struct MdxSeparator::Runtime
    {
        juce::DynamicLibrary library;
        std::unique_ptr<Ort::Env> env;
        std::unique_ptr<Ort::Session> session;   // un seul modèle ouvert à la fois
        const MdxModel* sessionModel = nullptr;
    };

    MdxSeparator::MdxSeparator (juce::File folder) : modelFolder (std::move (folder)) {}

    namespace
    {
        const char* const roformerFile = "model_bs_roformer_ep_317_sdr_12.9755.ckpt";
    }

    std::vector<MdxSeparator::ModelFile> MdxSeparator::getRequiredFiles (bool maximum)
    {
        std::vector<ModelFile> files;
        for (const auto& model : MdxModel::all())
            if (! maximum || juce::String (model.name) == "drums" || juce::String (model.name) == "bass")
                files.push_back ({ model.fileName, model.size, model.tailMd5 });
        if (maximum)
            files.push_back ({ roformerFile, 639331213, "53f707017bfcbb56f5e1bfac420d6732" });
        return files;
    }

    bool MdxSeparator::isValidFile (const ModelFile& model, const juce::File& file)
    {
        if (file.getSize() != model.size)
            return false;
        juce::FileInputStream in (file);
        if (! in.openedOk() || ! in.setPosition (model.size - 10000 * 1024))
            return false;
        juce::MemoryBlock tail;
        in.readIntoMemoryBlock (tail, 10000 * 1024);
        return juce::MD5 (tail).toHexString() == model.tailMd5;
    }

    juce::String MdxSeparator::downloadUrl (const juce::String& fileName)
    {
        return "https://github.com/TRvlvr/model_repo/releases/download/all_public_uvr_models/" + fileName;
    }

    MdxSeparator::~MdxSeparator()
    {
        if (runtime != nullptr)
        {
            runtime->session.reset();   // la session avant l'environnement
            runtime->env.reset();
        }
    }

    juce::File MdxSeparator::findOnnxRuntime()
    {
        const auto exeFolder = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
       #if JUCE_MAC
        const char* name = "libonnxruntime.1.22.0.dylib";
       #elif JUCE_WINDOWS
        const char* name = "onnxruntime.dll";
       #else
        const char* name = "libonnxruntime.so.1.22.0";
       #endif
        for (const auto& candidate : { exeFolder.getChildFile (name), exeFolder.getSiblingFile ("Frameworks").getChildFile (name) })
            if (candidate.existsAsFile())
                return candidate;
        return {};
    }

    bool MdxSeparator::runModel (const MdxModel& model, std::vector<float>& tensor, juce::String& error)
    {
        try
        {
            if (runtime == nullptr)
            {
                auto rt = std::make_unique<Runtime>();
                const auto path = findOnnxRuntime();
                if (path == juce::File() || ! rt->library.open (path.getFullPathName()))
                {
                    error = juce::String::fromUTF8 ("ONNX Runtime introuvable à côté de l'application.");
                    return false;
                }
                using GetApiBase = const OrtApiBase* (*)();
                const auto getApiBase = reinterpret_cast<GetApiBase> (rt->library.getFunction ("OrtGetApiBase"));
                const auto* api = getApiBase != nullptr ? getApiBase()->GetApi (ORT_API_VERSION) : nullptr;
                if (api == nullptr)
                {
                    error = juce::String::fromUTF8 ("Version d'ONNX Runtime incompatible.");
                    return false;
                }
                Ort::InitApi (api);
                rt->env = std::make_unique<Ort::Env> (ORT_LOGGING_LEVEL_WARNING, "docdj");
                runtime = std::move (rt);
            }

            if (runtime->sessionModel != &model)
            {
                runtime->session.reset();
                runtime->sessionModel = nullptr;
                const auto file = modelFolder.getChildFile (model.fileName);
                Ort::SessionOptions options;
                // Le thread audio a sa priorité temps réel : on peut prendre presque tous les cœurs.
                options.SetIntraOpNumThreads (juce::jmax (1, juce::SystemStats::getNumCpus() - 2));
                options.SetGraphOptimizationLevel (GraphOptimizationLevel::ORT_ENABLE_ALL);
                options.DisableCpuMemArena();   // la mémoire est rendue après chaque tranche
               #if JUCE_WINDOWS
                runtime->session = std::make_unique<Ort::Session> (*runtime->env, file.getFullPathName().toWideCharPointer(), options);
               #else
                runtime->session = std::make_unique<Ort::Session> (*runtime->env, file.getFullPathName().toRawUTF8(), options);
               #endif
                runtime->sessionModel = &model;
            }

            auto& session = *runtime->session;
            Ort::AllocatorWithDefaultOptions allocator;
            const auto inputName = session.GetInputNameAllocated (0, allocator);
            const auto outputName = session.GetOutputNameAllocated (0, allocator);
            const std::array<int64_t, 4> shape { 1, 4, model.bins, model.frames };
            const auto memory = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
            auto input = Ort::Value::CreateTensor<float> (memory, tensor.data(), tensor.size(), shape.data(), shape.size());
            const char* inputs[] = { inputName.get() };
            const char* outputs[] = { outputName.get() };
            auto result = session.Run (Ort::RunOptions { nullptr }, inputs, &input, 1, outputs, 1);
            const auto* data = result[0].GetTensorData<float>();
            std::copy (data, data + tensor.size(), tensor.begin());
            return true;
        }
        catch (const std::exception& e)
        {
            error = juce::String::fromUTF8 ("Erreur du modèle : ") + juce::String::fromUTF8 (e.what());
            return false;
        }
    }

    void MdxSeparator::releaseSession()
    {
        if (runtime != nullptr)
        {
            runtime->session.reset();
            runtime->sessionModel = nullptr;
        }
    }

    // ------------------------------------------------------------------ séparation

    bool MdxSeparator::separateOne (const MdxModel& model, const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& out,
                                    const std::function<bool (float)>& progress, juce::String& error, bool denoise)
    {
        // Comme Ultimate Vocal Remover : tranches de (frames − 1) × hop échantillons qui se recouvrent
        // de moitié, chacune pondérée par une fenêtre de Hann ; les 3 premières cases (sous 15 Hz)
        // sont mises à zéro ; débruitage : (f(x) − f(−x)) / 2 enlève le bruit propre au modèle.
        const auto n = mix.getNumSamples();
        const int chunk = MdxModel::hop * (model.frames - 1);
        const int trim = model.fftSize / 2;
        const int generated = chunk - 2 * trim;
        const int pad = generated + trim - n % generated;
        const int paddedLength = trim + n + pad;
        const int step = chunk / 2;

        std::array<std::vector<float>, 2> padded, sum;
        std::vector<float> weight ((size_t) paddedLength, 0.0f);
        for (int c = 0; c < 2; ++c)
        {
            padded[(size_t) c].assign ((size_t) paddedLength + (size_t) chunk, 0.0f);
            sum[(size_t) c].assign ((size_t) paddedLength, 0.0f);
            std::copy_n (mix.getReadPointer (juce::jmin (c, mix.getNumChannels() - 1)), n, padded[(size_t) c].begin() + trim);
        }

        const Stft stft (model.fftSize);
        const auto bins = stft.getNumBins();
        const auto tensorSize = (size_t) 4 * (size_t) model.bins * (size_t) model.frames;
        std::vector<float> tensor (tensorSize), negative (denoise ? tensorSize : 0);
        std::vector<std::complex<float>> spectrum;
        std::vector<float> segmentOut ((size_t) chunk);
        auto at = [&model] (int channel, int k, int t)
        {
            return ((size_t) channel * (size_t) model.bins + (size_t) k) * (size_t) model.frames + (size_t) t;
        };

        const auto numSegments = (paddedLength + step - 1) / step;
        for (int s = 0; s < numSegments; ++s)
        {
            if (progress && ! progress ((float) s / (float) numSegments))
                return false;
            const auto start = s * step;
            const auto length = juce::jmin (chunk, paddedLength - start);

            for (int c = 0; c < 2; ++c)
            {
                int frames = 0;
                stft.forward (padded[(size_t) c].data() + start, chunk, spectrum, frames);
                jassert (frames == model.frames);
                for (int k = 0; k < model.bins; ++k)
                    for (int t = 0; t < model.frames; ++t)
                    {
                        const auto v = k < 3 ? std::complex<float>() : spectrum[(size_t) k * (size_t) frames + (size_t) t];
                        tensor[at (2 * c, k, t)] = v.real();
                        tensor[at (2 * c + 1, k, t)] = v.imag();
                    }
            }

            if (denoise)
                for (size_t i = 0; i < tensorSize; ++i)
                    negative[i] = -tensor[i];
            if (! runModel (model, tensor, error) || (denoise && ! runModel (model, negative, error)))
                return false;
            if (denoise)
                for (size_t i = 0; i < tensorSize; ++i)
                    tensor[i] = 0.5f * (tensor[i] - negative[i]);

            // Fenêtre de Hann sur la partie utile de la tranche (np.hanning, comme UVR).
            for (int c = 0; c < 2; ++c)
            {
                spectrum.assign ((size_t) bins * (size_t) model.frames, {});
                for (int k = 0; k < model.bins; ++k)
                    for (int t = 0; t < model.frames; ++t)
                        spectrum[(size_t) k * (size_t) model.frames + (size_t) t] = { tensor[at (2 * c, k, t)], tensor[at (2 * c + 1, k, t)] };
                stft.inverse (spectrum, model.frames, segmentOut.data(), chunk);

                auto& dest = sum[(size_t) c];
                for (int i = 0; i < length; ++i)
                {
                    const auto w = length > 1 ? (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / (length - 1))) : 1.0f;
                    dest[(size_t) (start + i)] += segmentOut[(size_t) i] * w;
                    if (c == 0)
                        weight[(size_t) (start + i)] += w;
                }
            }
        }

        out.setSize (2, n);
        for (int c = 0; c < 2; ++c)
        {
            auto* dest = out.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                const auto j = (size_t) (trim + i);
                dest[i] = weight[j] > 1.0e-6f ? sum[(size_t) c][j] / weight[j] * model.compensate : 0.0f;
            }
        }
        return true;
    }

    juce::AudioBuffer<float> MdxSeparator::minSpectrum (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        const auto n = juce::jmin (a.getNumSamples(), b.getNumSamples());
        juce::AudioBuffer<float> out (2, n);
        const Stft stft (2048, 512);
        std::vector<std::complex<float>> sa, sb;
        for (int c = 0; c < 2; ++c)
        {
            int frames = 0;
            stft.forward (a.getReadPointer (juce::jmin (c, a.getNumChannels() - 1)), n, sa, frames);
            stft.forward (b.getReadPointer (juce::jmin (c, b.getNumChannels() - 1)), n, sb, frames);
            for (size_t i = 0; i < sa.size(); ++i)
                if (std::norm (sb[i]) < std::norm (sa[i]))
                    sa[i] = sb[i];
            stft.inverse (sa, frames, out.getWritePointer (c), n);
        }
        return out;
    }

    bool MdxSeparator::separate (const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& vocals,
                                 juce::AudioBuffer<float>& drums, juce::AudioBuffer<float>& bass,
                                 const std::function<bool (float)>& progress, juce::String& error)
    {
        for (const auto& model : getRequiredFiles (maximumQuality))
            if (! modelFolder.getChildFile (model.fileName).existsAsFile())
            {
                error = juce::String::fromUTF8 ("Modèle manquant : ") + model.fileName;
                return false;
            }

        // Parts du travail (la voix est la plus longue).
        const std::array<float, 5> shares = maximumQuality ? std::array<float, 5> { 0.0f, 0.86f, 0.86f, 0.93f, 1.0f }
                                                           : std::array<float, 5> { 0.0f, 0.36f, 0.72f, 0.86f, 1.0f };
        auto stage = [&progress, &shares] (int index)
        {
            return [&progress, &shares, index] (float p)
            {
                return ! progress || progress (shares[(size_t) index] + p * (shares[(size_t) index + 1] - shares[(size_t) index]));
            };
        };

        if (maximumQuality)
        {
            // Voix : BS-RoFormer (poids gardés en mémoire pour les morceaux suivants).
            if (roformer == nullptr)
            {
                auto model = std::make_unique<BsRoformer>();
                if (! model->load (modelFolder.getChildFile (roformerFile), error))
                    return false;
                roformer = std::move (model);
            }
            if (! roformer->separate (mix, vocals, stage (0)))
                return false;
        }
        else
        {
            juce::AudioBuffer<float> first, second;
            const bool ok = separateOne (MdxModel::get ("voc_ft"), mix, first, stage (0), error)
                            && separateOne (MdxModel::get ("kim_vocal_2"), mix, second, stage (1), error);
            if (! ok)
            {
                releaseSession();
                return false;
            }
            vocals = minSpectrum (first, second);
        }

        // Instrumental = mélange − voix : la batterie et la basse sont cherchées sans la voix.
        const auto n = mix.getNumSamples();
        juce::AudioBuffer<float> instrumental (2, n);
        for (int c = 0; c < 2; ++c)
        {
            instrumental.copyFrom (c, 0, mix, juce::jmin (c, mix.getNumChannels() - 1), 0, n);
            instrumental.addFrom (c, 0, vocals, c, 0, n, -1.0f);
        }
        const bool ok = separateOne (MdxModel::get ("drums"), instrumental, drums, stage (2), error)
                        && separateOne (MdxModel::get ("bass"), instrumental, bass, stage (3), error);
        releaseSession();
        return ok && (! progress || progress (1.0f));
    }

    juce::AudioBuffer<float> resampleBuffer (const juce::AudioBuffer<float>& input, double fromRate, double toRate, int outputLength)
    {
        const auto ratio = fromRate / toRate;
        if (outputLength < 0)
            outputLength = (int) std::ceil (input.getNumSamples() / ratio);
        juce::AudioBuffer<float> output (2, outputLength);
        output.clear();
        for (int c = 0; c < 2; ++c)
        {
            if (std::abs (ratio - 1.0) < 1.0e-9)
            {
                output.copyFrom (c, 0, input, juce::jmin (c, input.getNumChannels() - 1), 0, juce::jmin (outputLength, input.getNumSamples()));
                continue;
            }
            juce::WindowedSincInterpolator interpolator;
            // L'interpolateur lit un peu en avance : on lui donne une copie allongée de silence.
            std::vector<float> source ((size_t) input.getNumSamples() + 256, 0.0f);
            std::copy_n (input.getReadPointer (juce::jmin (c, input.getNumChannels() - 1)), input.getNumSamples(), source.begin());
            interpolator.process (ratio, source.data(), output.getWritePointer (c), outputLength,
                                  (int) source.size(), 0);
        }
        return output;
    }
}
