// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "StemsEngine/DrumSplitter.h"

#include <cmath>
#include <random>
#include <thread>
#include <vector>

#include "StemsEngine/StemSeparator.h"

namespace docdj
{
    namespace
    {
        /** Fait tourner f (début, fin) sur des tranches de [0, count) en parallèle. */
        template <typename Function>
        void parallelFor (int count, int threads, Function&& f)
        {
            if (threads <= 1 || count < 64)
            {
                f (0, count, 0);
                return;
            }
            std::vector<std::thread> pool;
            const auto per = (count + threads - 1) / threads;
            for (int i = 0; i < threads; ++i)
            {
                const auto begin = i * per, end = juce::jmin (count, begin + per);
                if (begin < end)
                    pool.emplace_back ([&f, begin, end, i] { f (begin, end, i); });
            }
            for (auto& t : pool)
                t.join();
        }
    }

    bool DrumSplitter::split (const juce::AudioBuffer<float>& drums, double sampleRate,
                              juce::AudioBuffer<float>& kick, juce::AudioBuffer<float>& hihat,
                              const std::function<bool()>& keepGoing)
    {
        const auto n = drums.getNumSamples();
        kick.setSize (2, n);
        hihat.setSize (2, n);
        kick.clear();
        hihat.clear();
        if (n < fftSize)
            return true;

        const Stft stft (fftSize, hop);
        const int F = stft.getNumBins();
        constexpr int K = 3 * componentsPerPart;
        const int threads = juce::jlimit (1, 16, (int) std::thread::hardware_concurrency() - 1);

        // Spectre d'amplitude (moyenne des deux canaux), rangé trame par trame : V[t * F + f].
        int T = 0;
        std::vector<float> V;
        {
            std::vector<std::complex<float>> spectrum;
            for (int c = 0; c < 2; ++c)
            {
                stft.forward (drums.getReadPointer (juce::jmin (c, drums.getNumChannels() - 1)), n, spectrum, T);
                if (c == 0)
                    V.assign ((size_t) F * (size_t) T, 1.0e-9f);
                for (int f = 0; f < F; ++f)
                    for (int t = 0; t < T; ++t)
                        V[(size_t) t * (size_t) F + (size_t) f] += 0.5f * std::abs (spectrum[(size_t) f * (size_t) T + (size_t) t]);
            }
        }

        // Départ : composantes au hasard dans leur bande (les zéros restent des zéros).
        std::mt19937 random (1);
        std::uniform_real_distribution<float> uniform (0.5f, 1.0f);
        std::vector<float> W ((size_t) K * (size_t) F), H ((size_t) K * (size_t) T);   // W[k * F + f], H[k * T + t]
        double mean = 0.0;
        for (auto v : V)
            mean += v;
        mean /= (double) V.size();
        for (int k = 0; k < K; ++k)
            for (int f = 0; f < F; ++f)
            {
                const auto hz = (double) f * sampleRate / fftSize;
                double shape;
                if (k < componentsPerPart)
                    shape = hz < 1500.0 ? std::exp (-hz / 300.0) : 0.0;     // kick
                else if (k < 2 * componentsPerPart)
                    shape = hz > 4000.0 ? 1.0 : 0.0;                         // charleston
                else
                    shape = hz > 120.0 ? 1.0 : 0.05;                         // caisse claire et le reste
                W[(size_t) k * (size_t) F + (size_t) f] = uniform (random) * (float) shape;
            }
        for (auto& h : H)
            h = uniform (random) * (float) mean;

        std::vector<std::vector<float>> numerators ((size_t) threads, std::vector<float> ((size_t) K * (size_t) F));
        for (int iteration = 0; iteration < iterations; ++iteration)
        {
            if (keepGoing && ! keepGoing())
                return false;

            std::vector<float> columnSum ((size_t) K, 0.0f);
            for (int k = 0; k < K; ++k)
                for (int f = 0; f < F; ++f)
                    columnSum[(size_t) k] += W[(size_t) k * (size_t) F + (size_t) f];

            // H ← H · (Wᵀ (V / WH)) / (Wᵀ 1), trame par trame.
            parallelFor (T, threads, [&] (int begin, int end, int)
            {
                std::vector<float> wh ((size_t) F);
                for (int t = begin; t < end; ++t)
                {
                    std::fill (wh.begin(), wh.end(), 1.0e-9f);
                    for (int k = 0; k < K; ++k)
                    {
                        const auto h = H[(size_t) k * (size_t) T + (size_t) t];
                        const auto* w = &W[(size_t) k * (size_t) F];
                        for (int f = 0; f < F; ++f)
                            wh[(size_t) f] += w[f] * h;
                    }
                    const auto* v = &V[(size_t) t * (size_t) F];
                    for (int f = 0; f < F; ++f)
                        wh[(size_t) f] = v[f] / wh[(size_t) f];
                    for (int k = 0; k < K; ++k)
                    {
                        const auto* w = &W[(size_t) k * (size_t) F];
                        float dot = 0.0f;
                        for (int f = 0; f < F; ++f)
                            dot += w[f] * wh[(size_t) f];
                        H[(size_t) k * (size_t) T + (size_t) t] *= dot / (columnSum[(size_t) k] + 1.0e-9f);
                    }
                }
            });

            // W ← W · ((V / WH) Hᵀ) / (1 Hᵀ), sommes partielles par fil puis réunies.
            parallelFor (T, threads, [&] (int begin, int end, int thread)
            {
                auto& num = numerators[(size_t) thread];
                std::fill (num.begin(), num.end(), 0.0f);
                std::vector<float> wh ((size_t) F);
                for (int t = begin; t < end; ++t)
                {
                    std::fill (wh.begin(), wh.end(), 1.0e-9f);
                    for (int k = 0; k < K; ++k)
                    {
                        const auto h = H[(size_t) k * (size_t) T + (size_t) t];
                        const auto* w = &W[(size_t) k * (size_t) F];
                        for (int f = 0; f < F; ++f)
                            wh[(size_t) f] += w[f] * h;
                    }
                    const auto* v = &V[(size_t) t * (size_t) F];
                    for (int f = 0; f < F; ++f)
                        wh[(size_t) f] = v[f] / wh[(size_t) f];
                    for (int k = 0; k < K; ++k)
                    {
                        const auto h = H[(size_t) k * (size_t) T + (size_t) t];
                        auto* out = &num[(size_t) k * (size_t) F];
                        for (int f = 0; f < F; ++f)
                            out[f] += wh[(size_t) f] * h;
                    }
                }
            });

            for (int k = 0; k < K; ++k)
            {
                double rowSum = 0.0;
                for (int t = 0; t < T; ++t)
                    rowSum += H[(size_t) k * (size_t) T + (size_t) t];
                double norm = 0.0;
                for (int f = 0; f < F; ++f)
                {
                    float num = 0.0f;
                    for (auto& partial : numerators)
                        num += partial[(size_t) k * (size_t) F + (size_t) f];
                    auto& w = W[(size_t) k * (size_t) F + (size_t) f];
                    w *= num / (float) (rowSum + 1.0e-9);
                    norm += w;
                }
                // Normalisation : W en colonnes de somme 1, l'énergie passe dans H.
                const auto scale = (float) (norm + 1.0e-9);
                for (int f = 0; f < F; ++f)
                    W[(size_t) k * (size_t) F + (size_t) f] /= scale;
                for (int t = 0; t < T; ++t)
                    H[(size_t) k * (size_t) T + (size_t) t] *= scale;
            }
        }

        // Masques doux : part de chaque groupe dans le modèle, appliquée au spectre de chaque canal.
        std::vector<std::complex<float>> spectrum, masked;
        std::vector<float> parts ((size_t) 3 * (size_t) F);
        for (int c = 0; c < 2; ++c)
        {
            int frames = 0;
            stft.forward (drums.getReadPointer (juce::jmin (c, drums.getNumChannels() - 1)), n, spectrum, frames);
            for (int target = 0; target < 2; ++target)
            {
                masked.assign (spectrum.size(), {});
                for (int t = 0; t < T; ++t)
                {
                    std::fill (parts.begin(), parts.end(), 0.0f);
                    for (int k = 0; k < K; ++k)
                    {
                        const auto group = (size_t) (k / componentsPerPart);
                        const auto h = H[(size_t) k * (size_t) T + (size_t) t];
                        for (int f = 0; f < F; ++f)
                            parts[group * (size_t) F + (size_t) f] += W[(size_t) k * (size_t) F + (size_t) f] * h;
                    }
                    for (int f = 0; f < F; ++f)
                    {
                        const auto total = parts[(size_t) f] + parts[(size_t) F + (size_t) f] + parts[(size_t) 2 * F + (size_t) f] + 1.0e-12f;
                        const auto mask = parts[(size_t) target * (size_t) F + (size_t) f] / total;
                        const auto index = (size_t) f * (size_t) T + (size_t) t;
                        masked[index] = spectrum[index] * mask;
                    }
                }
                stft.inverse (masked, frames, (target == 0 ? kick : hihat).getWritePointer (c), n);
            }
        }
        return true;
    }
}
