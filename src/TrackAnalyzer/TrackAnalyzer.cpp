// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "TrackAnalyzer/TrackAnalyzer.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include <juce_dsp/juce_dsp.h>

#include "BPMEngine/BpmMath.h"

namespace docdj
{
    namespace analysis
    {
        namespace
        {
            constexpr int onsetOrder = 9;          // trames de 512 échantillons (46 ms à 11 kHz)
            constexpr int onsetHop = 110;          // ≈ 10 ms
            constexpr double minTempo = 60.0, maxTempo = 200.0;

            /** Netteté de la grille pour une période donnée (en trames) : les attaques repliées sur
                un temps, en 48 cases ; plus elles se regroupent, plus le score est haut. */
            double foldScore (const std::vector<float>& onsets, double period, std::vector<double>& bins)
            {
                std::fill (bins.begin(), bins.end(), 0.0);
                const auto numBins = (double) bins.size();
                for (size_t n = 0; n < onsets.size(); ++n)
                {
                    const auto phase = std::fmod ((double) n, period) / period;
                    bins[(size_t) juce::jlimit (0, (int) numBins - 1, (int) (phase * numBins))] += onsets[n];
                }
                double sum = 0.0, sumSquares = 0.0;
                for (auto v : bins)
                {
                    sum += v;
                    sumSquares += v * v;
                }
                return sum > 0.0 ? sumSquares / (sum * sum) : 0.0;
            }
        }

        std::vector<float> downmix (const juce::AudioBuffer<float>& audio, double sampleRate, double& newRate)
        {
            const auto factor = juce::jmax (1, (int) std::round (sampleRate / 11025.0));
            newRate = sampleRate / factor;
            const auto length = audio.getNumSamples() / factor;
            std::vector<float> mono ((size_t) juce::jmax (0, length));
            const auto* left = audio.getReadPointer (0);
            const auto* right = audio.getReadPointer (audio.getNumChannels() > 1 ? 1 : 0);

            for (int i = 0; i < length; ++i)
            {
                float sum = 0.0f;   // moyenne des échantillons : un passe-bas suffisant ici
                for (int k = 0; k < factor; ++k)
                    sum += left[i * factor + k] + right[i * factor + k];
                mono[(size_t) i] = sum * 0.5f / (float) factor;
            }
            return mono;
        }

        std::vector<float> onsetEnvelope (const std::vector<float>& mono, double rate, double& frameRate, bool lowOnly)
        {
            constexpr int size = 1 << onsetOrder;
            frameRate = rate / onsetHop;
            std::vector<float> flux;
            if ((int) mono.size() < size * 2)
                return flux;
            // Graves seuls (sous 200 Hz) : la grosse caisse, qui marque le temps en musique de danse.
            const auto lastBin = lowOnly ? juce::jmax (2, (int) (200.0 * size / rate)) : size / 2;

            juce::dsp::FFT fft (onsetOrder);
            juce::dsp::WindowingFunction<float> window ((size_t) size, juce::dsp::WindowingFunction<float>::hann, false);
            std::vector<float> frame ((size_t) size * 2), previous ((size_t) size / 2 + 1, 0.0f);

            const auto frames = ((int) mono.size() - size) / onsetHop;
            flux.reserve ((size_t) frames);
            for (int f = 0; f < frames; ++f)
            {
                std::fill (frame.begin(), frame.end(), 0.0f);
                std::copy_n (mono.begin() + f * onsetHop, size, frame.begin());
                window.multiplyWithWindowingTable (frame.data(), (size_t) size);
                fft.performFrequencyOnlyForwardTransform (frame.data(), true);

                float sum = 0.0f;
                for (int k = 1; k <= lastBin; ++k)
                {
                    const auto magnitude = std::log1p (100.0f * frame[(size_t) k]);
                    sum += juce::jmax (0.0f, magnitude - previous[(size_t) k]);
                    previous[(size_t) k] = magnitude;
                }
                flux.push_back (sum);
            }

            // On retire la moyenne locale (0,5 s) et on garde les montées.
            const auto half = (int) (0.25 * frameRate);
            std::vector<float> result (flux.size());
            double running = 0.0;
            int count = 0;
            for (int n = 0, lo = 0, hi = 0; n < (int) flux.size(); ++n)
            {
                while (hi < (int) flux.size() && hi <= n + half) { running += flux[(size_t) hi++]; ++count; }
                while (lo < n - half) { running -= flux[(size_t) lo++]; --count; }
                result[(size_t) n] = juce::jmax (0.0f, flux[(size_t) n] - (float) (running / juce::jmax (1, count)));
            }
            return result;
        }

        double estimateTempo (const std::vector<float>& onsets, double frameRate)
        {
            const auto n = (int) onsets.size();
            if (n < (int) (8.0 * frameRate))
                return 0.0;

            // 1) Tempos de 60 à 200 BPM tous les 0,25 : les attaques repliées sur un temps, par tranches
            //    de 20 s (un tempo approché suffit sur 20 s), pondérées vers 115 BPM.
            std::vector<double> bins (48);
            const int segment = (int) (20.0 * frameRate), segmentHop = segment / 2;
            auto segmentScore = [&] (double tempo)
            {
                const auto period = 60.0 * frameRate / tempo;
                double total = 0.0;
                int count = 0;
                for (int from = 0; from + segment / 2 < n; from += segmentHop)
                {
                    const auto to = juce::jmin (n, from + segment);
                    const std::vector<float> part (onsets.begin() + from, onsets.begin() + to);
                    total += foldScore (part, period, bins);
                    ++count;
                }
                return count > 0 ? total / count : 0.0;
            };

            double coarse = 0.0, bestScore = -1.0;
            for (double tempo = minTempo; tempo <= maxTempo; tempo += 0.25)
            {
                const auto octaves = std::log2 (tempo / 115.0);
                const auto weight = std::exp (-0.5 * octaves * octaves / (0.8 * 0.8));
                const auto score = (segmentScore (tempo) - 1.0 / (double) bins.size()) * weight;
                if (score > bestScore)
                {
                    bestScore = score;
                    coarse = tempo;
                }
            }
            if (coarse <= 0.0)
                return 0.0;

            // 2) Recherche fine sur tout le morceau, au 0,01 puis au 0,002 BPM.
            auto search = [&] (double from, double to, double step)
            {
                double best = coarse, bestFold = -1.0;
                for (double tempo = from; tempo <= to; tempo += step)
                {
                    const auto score = foldScore (onsets, 60.0 * frameRate / tempo, bins);
                    if (score > bestFold)
                    {
                        bestFold = score;
                        best = tempo;
                    }
                }
                return best;
            };
            auto tempo = search (coarse - 0.3, coarse + 0.3, 0.01);
            tempo = search (tempo - 0.02, tempo + 0.02, 0.002);

            if (std::abs (tempo - std::round (tempo)) < 0.03)
                tempo = std::round (tempo);
            return bpm::clean (tempo);
        }

        double findFirstBeat (const std::vector<float>& onsets, double frameRate, double tempo)
        {
            if (tempo <= 0.0 || onsets.empty())
                return 0.0;
            const auto period = 60.0 * frameRate / tempo;   // en trames
            std::vector<double> bins (240, 0.0);
            for (size_t n = 0; n < onsets.size(); ++n)
            {
                const auto phase = std::fmod ((double) n, period) / period;
                // Un peu d'étalement : une attaque compte aussi pour les cases voisines.
                for (int d = -2; d <= 2; ++d)
                {
                    auto b = (int) (phase * (double) bins.size()) + d;
                    b = (b + (int) bins.size()) % (int) bins.size();
                    bins[(size_t) b] += onsets[n] * (3 - std::abs (d));
                }
            }
            const auto best = (int) (std::max_element (bins.begin(), bins.end()) - bins.begin());
            const auto phaseFrames = (best + 0.5) / (double) bins.size() * period;

            // Une attaque au temps t monte dans le flux quand elle entre au centre de la trame.
            const auto latency = (double) ((1 << onsetOrder) - onsetHop) / (frameRate * onsetHop);
            const auto beatSeconds = 60.0 / tempo;
            auto first = phaseFrames / frameRate + latency;
            first = std::fmod (first, beatSeconds);
            if (first < 0.0)
                first += beatSeconds;
            return first;
        }

        int detectKey (const std::vector<float>& mono, double rate)
        {
            constexpr int order = 12;   // 4096 échantillons
            constexpr int size = 1 << order;
            if ((int) mono.size() < size * 4)
                return -1;

            juce::dsp::FFT fft (order);
            juce::dsp::WindowingFunction<float> window ((size_t) size, juce::dsp::WindowingFunction<float>::hann, false);
            std::vector<float> frame ((size_t) size * 2);
            std::array<double, 12> chroma {};

            // Correspondance case FFT → classe de hauteur (Do = 0), de 55 Hz à 2 kHz.
            std::vector<int> pitchClass ((size_t) size / 2 + 1, -1);
            for (int k = 1; k <= size / 2; ++k)
            {
                const auto frequency = k * rate / size;
                if (frequency >= 55.0 && frequency <= 2000.0)
                    pitchClass[(size_t) k] = ((int) std::lround (12.0 * std::log2 (frequency / 440.0)) + 9 + 1200) % 12;
            }

            for (size_t start = 0; start + size <= mono.size(); start += size / 2)
            {
                std::fill (frame.begin(), frame.end(), 0.0f);
                std::copy_n (mono.begin() + (long) start, size, frame.begin());
                window.multiplyWithWindowingTable (frame.data(), (size_t) size);
                fft.performFrequencyOnlyForwardTransform (frame.data(), true);
                for (int k = 1; k <= size / 2; ++k)
                    if (const auto pc = pitchClass[(size_t) k]; pc >= 0)
                        chroma[(size_t) pc] += std::log1p (10.0 * frame[(size_t) k]);
            }

            static constexpr double major[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
            static constexpr double minor[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

            auto correlation = [&chroma] (const double* profile, int tonic)
            {
                double meanA = 0.0, meanB = 0.0;
                for (int i = 0; i < 12; ++i)
                {
                    meanA += chroma[(size_t) i];
                    meanB += profile[i];
                }
                meanA /= 12.0;
                meanB /= 12.0;
                double num = 0.0, da = 0.0, db = 0.0;
                for (int i = 0; i < 12; ++i)
                {
                    const auto a = chroma[(size_t) ((i + tonic) % 12)] - meanA;
                    const auto b = profile[i] - meanB;
                    num += a * b;
                    da += a * a;
                    db += b * b;
                }
                return (da > 0.0 && db > 0.0) ? num / std::sqrt (da * db) : 0.0;
            };

            int best = -1;
            double bestScore = -2.0;
            for (int tonic = 0; tonic < 12; ++tonic)
                for (int mode = 0; mode < 2; ++mode)
                    if (const auto score = correlation (mode == 0 ? major : minor, tonic); score > bestScore)
                    {
                        bestScore = score;
                        best = tonic + 12 * mode;
                    }
            return bestScore > 0.3 ? best : -1;
        }

        juce::String keyName (int keyIndex)
        {
            if (keyIndex < 0 || keyIndex >= 24)
                return {};
            static const char* majorNames[] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
            static const char* minorNames[] = { "Cm", "C#m", "Dm", "Ebm", "Em", "Fm", "F#m", "Gm", "G#m", "Am", "Bbm", "Bm" };
            const auto tonic = keyIndex % 12;
            const bool isMinor = keyIndex >= 12;
            const auto majorTonic = isMinor ? (tonic + 3) % 12 : tonic;   // relatif majeur
            const auto camelot = ((majorTonic * 7) % 12 + 7) % 12 + 1;
            return juce::String (camelot) + (isMinor ? "A" : "B") + juce::String::fromUTF8 (" · ")
                   + (isMinor ? minorNames[tonic] : majorNames[tonic]);
        }
    }

    AnalysisResult analyzeTrack (const juce::AudioBuffer<float>& audio, double sampleRate,
                                 const std::function<bool()>& shouldContinue)
    {
        AnalysisResult result;
        if (audio.getNumSamples() < (int) sampleRate || sampleRate <= 0.0)
            return result;

        double rate = 0.0, frameRate = 0.0;
        const auto mono = analysis::downmix (audio, sampleRate, rate);
        if (shouldContinue && ! shouldContinue())
            return result;

        const auto onsets = analysis::onsetEnvelope (mono, rate, frameRate, false);
        if (shouldContinue && ! shouldContinue())
            return result;

        // Les attaques des graves (grosse caisse) comptent plus : elles marquent le temps.
        auto beatOnsets = analysis::onsetEnvelope (mono, rate, frameRate, true);
        const auto lowSum = std::accumulate (beatOnsets.begin(), beatOnsets.end(), 0.0);
        const auto allSum = std::accumulate (onsets.begin(), onsets.end(), 0.0);
        if (lowSum > 0.0 && allSum > 0.0)
            for (size_t i = 0; i < beatOnsets.size() && i < onsets.size(); ++i)
                beatOnsets[i] = (float) (3.0 * beatOnsets[i] / lowSum + onsets[i] / allSum);
        else
            beatOnsets = onsets;
        if (shouldContinue && ! shouldContinue())
            return result;
        result.bpm = analysis::estimateTempo (beatOnsets, frameRate);
        if (shouldContinue && ! shouldContinue())
            return result;
        result.firstBeat = analysis::findFirstBeat (beatOnsets, frameRate, result.bpm);
        if (shouldContinue && ! shouldContinue())
            return result;

        result.keyIndex = analysis::detectKey (mono, rate);
        result.key = analysis::keyName (result.keyIndex);
        result.valid = true;
        return result;
    }
}
