// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "StemsEngine/StemSeparator.h"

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

    const std::array<MdxModel, 3>& MdxModel::all()
    {
        static const std::array<MdxModel, 3> models { {
            { "vocals", "kuielab_a_vocals.onnx", 6144, "5f6483271e1efb9bfb59e4a3e6d4d098", 29703204 },
            { "drums",  "kuielab_a_drums.onnx",  4096, "dc41ede5961d50f277eb846db17f5319", 29703204 },
            { "bass",   "kuielab_a_bass.onnx",  16384, "6703e39f36f18aa7855ee1047765621d", 29703204 },
        } };
        return models;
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

    Stft::Stft (int fftSize) : size (fftSize), window ((size_t) fftSize)
    {
        for (int i = 0; i < size; ++i)   // Hann « périodique », comme torch.hann_window
            window[(size_t) i] = 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::twoPi * i / size);
    }

    void Stft::forward (const float* signal, int length, std::vector<std::complex<float>>& spectrum, int& numFrames) const
    {
        const auto half = size / 2;
        numFrames = length / MdxModel::hop + 1;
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
            const auto start = t * MdxModel::hop - half;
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
        const auto total = size + MdxModel::hop * (numFrames - 1);
        std::vector<float> sum ((size_t) total, 0.0f), weight ((size_t) total, 0.0f), frame ((size_t) size);
        std::vector<std::complex<float>> in ((size_t) bins);
        const pocketfft::shape_t shape { (size_t) size };
        const pocketfft::stride_t strideIn { sizeof (std::complex<float>) }, strideOut { sizeof (float) };

        for (int t = 0; t < numFrames; ++t)
        {
            for (int k = 0; k < bins; ++k)
                in[(size_t) k] = spectrum[(size_t) k * (size_t) numFrames + (size_t) t];
            pocketfft::c2r (shape, strideIn, strideOut, 0, pocketfft::BACKWARD, in.data(), frame.data(), 1.0f / (float) size);
            const auto start = t * MdxModel::hop;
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
        std::array<std::unique_ptr<Ort::Session>, 3> sessions;
    };

    MdxSeparator::MdxSeparator (juce::File folder) : modelFolder (std::move (folder)) {}

    MdxSeparator::~MdxSeparator()
    {
        if (runtime != nullptr)
        {
            for (auto& s : runtime->sessions)
                s.reset();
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

            const auto index = (size_t) (&model - MdxModel::all().data());
            auto& session = runtime->sessions[index];
            if (session == nullptr)
            {
                const auto file = modelFolder.getChildFile (model.fileName);
                Ort::SessionOptions options;
                options.SetIntraOpNumThreads (juce::jmax (1, juce::SystemStats::getNumCpus() / 2));
                options.SetGraphOptimizationLevel (GraphOptimizationLevel::ORT_ENABLE_ALL);
                options.DisableCpuMemArena();   // la mémoire est rendue après chaque tranche
               #if JUCE_WINDOWS
                session = std::make_unique<Ort::Session> (*runtime->env, file.getFullPathName().toWideCharPointer(), options);
               #else
                session = std::make_unique<Ort::Session> (*runtime->env, file.getFullPathName().toRawUTF8(), options);
               #endif
            }

            Ort::AllocatorWithDefaultOptions allocator;
            const auto inputName = session->GetInputNameAllocated (0, allocator);
            const auto outputName = session->GetOutputNameAllocated (0, allocator);
            const std::array<int64_t, 4> shape { 1, 4, MdxModel::bins, MdxModel::frames };
            const auto memory = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
            auto input = Ort::Value::CreateTensor<float> (memory, tensor.data(), tensor.size(), shape.data(), shape.size());
            const char* inputs[] = { inputName.get() };
            const char* outputs[] = { outputName.get() };
            auto result = session->Run (Ort::RunOptions { nullptr }, inputs, &input, 1, outputs, 1);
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

    // ------------------------------------------------------------------ séparation

    bool MdxSeparator::separateOne (const MdxModel& model, const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& out,
                                    const std::function<bool (float)>& progress, juce::String& error)
    {
        const auto n = mix.getNumSamples();
        const int chunk = MdxModel::hop * (MdxModel::frames - 1);
        const int trim = model.fftSize / 2;
        const int generated = chunk - 2 * trim;
        const int pad = generated - n % generated;
        const int paddedLength = trim + n + pad + trim;

        std::array<std::vector<float>, 2> padded;
        for (int c = 0; c < 2; ++c)
        {
            padded[(size_t) c].assign ((size_t) paddedLength, 0.0f);
            std::copy_n (mix.getReadPointer (juce::jmin (c, mix.getNumChannels() - 1)), n, padded[(size_t) c].begin() + trim);
        }

        out.setSize (2, n);
        out.clear();
        const Stft stft (model.fftSize);
        const auto bins = stft.getNumBins();
        std::vector<float> tensor ((size_t) 4 * MdxModel::bins * MdxModel::frames);
        std::vector<std::complex<float>> spectrum;
        std::vector<float> segmentOut ((size_t) chunk);
        const auto numSegments = (n + pad) / generated;

        for (int s = 0; s < numSegments; ++s)
        {
            if (progress && ! progress ((float) s / (float) numSegments))
                return false;
            const auto start = s * generated;

            for (int c = 0; c < 2; ++c)
            {
                int frames = 0;
                stft.forward (padded[(size_t) c].data() + start, chunk, spectrum, frames);
                jassert (frames == MdxModel::frames);
                for (int k = 0; k < MdxModel::bins; ++k)
                    for (int t = 0; t < MdxModel::frames; ++t)
                    {
                        const auto v = spectrum[(size_t) k * (size_t) frames + (size_t) t];
                        tensor[((size_t) (2 * c) * MdxModel::bins + (size_t) k) * MdxModel::frames + (size_t) t] = v.real();
                        tensor[((size_t) (2 * c + 1) * MdxModel::bins + (size_t) k) * MdxModel::frames + (size_t) t] = v.imag();
                    }
            }

            if (! runModel (model, tensor, error))
                return false;

            for (int c = 0; c < 2; ++c)
            {
                spectrum.assign ((size_t) bins * MdxModel::frames, {});
                for (int k = 0; k < MdxModel::bins; ++k)
                    for (int t = 0; t < MdxModel::frames; ++t)
                        spectrum[(size_t) k * MdxModel::frames + (size_t) t] = {
                            tensor[((size_t) (2 * c) * MdxModel::bins + (size_t) k) * MdxModel::frames + (size_t) t],
                            tensor[((size_t) (2 * c + 1) * MdxModel::bins + (size_t) k) * MdxModel::frames + (size_t) t] };
                stft.inverse (spectrum, MdxModel::frames, segmentOut.data(), chunk);

                auto* dest = out.getWritePointer (c);
                for (int i = 0; i < generated; ++i)
                    if (const auto j = start + i; j < n)
                        dest[j] = segmentOut[(size_t) (trim + i)] * MdxModel::compensate;
            }
        }
        return true;
    }

    bool MdxSeparator::separate (const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& vocals,
                                 juce::AudioBuffer<float>& drums, juce::AudioBuffer<float>& bass,
                                 const std::function<bool (float)>& progress, juce::String& error)
    {
        juce::AudioBuffer<float>* outputs[] = { &vocals, &drums, &bass };
        for (int m = 0; m < 3; ++m)
        {
            const auto& model = MdxModel::all()[(size_t) m];
            if (! modelFolder.getChildFile (model.fileName).existsAsFile())
            {
                error = juce::String::fromUTF8 ("Modèle manquant : ") + model.fileName;
                return false;
            }
            auto partProgress = [&progress, m] (float p) { return ! progress || progress (((float) m + p) / 3.0f); };
            const bool ok = separateOne (model, mix, *outputs[m], partProgress, error);
            if (runtime != nullptr)
                runtime->sessions[(size_t) m].reset();   // un seul modèle en mémoire à la fois
            if (! ok)
                return false;
        }
        return ! progress || progress (1.0f);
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
