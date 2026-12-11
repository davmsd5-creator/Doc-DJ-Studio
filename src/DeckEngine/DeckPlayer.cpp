// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DeckEngine/DeckPlayer.h"

#include <cmath>
#include <vector>

#include "StemsEngine/StemSet.h"

JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wshadow", "-Wsign-conversion", "-Wconversion", "-Wfloat-equal",
                                     "-Wunused-parameter", "-Wshorten-64-to-32", "-Wimplicit-float-conversion")
JUCE_BEGIN_IGNORE_WARNINGS_MSVC (4244 4267 4456 4458 4100)
#include <signalsmith-stretch/signalsmith-stretch.h>
JUCE_END_IGNORE_WARNINGS_MSVC
JUCE_END_IGNORE_WARNINGS_GCC_LIKE

namespace docdj
{
    namespace
    {
        constexpr double maxKeyLockRatio = 2.2;          // au-delà, le Key Lock se met en pause
        constexpr double scratchFollowSeconds = 0.012;   // retard du disque sur la main
        constexpr double scratchSmoothSeconds = 0.004;
        constexpr double motorSeconds = 0.02;            // reprise du moteur après un scratch
        constexpr double nudgeShare = 0.1;               // un tour de jog sans toucher = 0,18 s de décalage
        constexpr double maxNudgeSpeed = 0.08;           // rattrapage de phase : ±8 % au plus
    }

    /** Le Key Lock : Signalsmith Stretch (licence MIT), avec ses tampons préparés à l'avance. */
    struct DeckPlayer::KeyLock
    {
        using Stretch = signalsmith::stretch::SignalsmithStretch<float>;
        Stretch stereo { 1234 };   // un bus : le deck entier
        Stretch quad { 1234 };     // deux bus : instrumental (canaux 0-1) et voix (canaux 2-3)
        std::array<std::vector<float>, 4> in, out, oldOut;
        std::array<std::vector<float>, 2> sum;
        int capacity = 0;
        double feedPosition = 0.0;     // prochaine position (morceau) donnée au Stretch
        double inputFraction = 0.0;
        bool needsReseed = true;
        bool wasActive = false;
        int current = 0;               // 0 : stereo, 1 : quad
        int previous = -1;             // instance qui s'efface pendant le fondu (-1 : aucune)
        int fadeDone = 0;
        static constexpr int fadeLength = 1024;   // ≈ 21 ms à 48 kHz, fondu à puissance constante

        Stretch& get (int which) noexcept { return which == 0 ? stereo : quad; }

        void prepare (double sampleRate, int maxBlock)
        {
            stereo.presetDefault (2, (float) sampleRate);
            quad.presetDefault (4, (float) sampleRate);
            capacity = (int) std::ceil (juce::jmax (stereo.outputSeekLength ((float) maxKeyLockRatio),
                                                    quad.outputSeekLength ((float) maxKeyLockRatio))) + maxBlock * 3 + 64;
            for (auto& v : in)
                v.assign ((size_t) capacity, 0.0f);
            for (auto& v : sum)
                v.assign ((size_t) capacity, 0.0f);
            for (auto* group : { &out, &oldOut })
                for (auto& v : *group)
                    v.assign ((size_t) maxBlock, 0.0f);

            // Un premier passage réserve toute la mémoire interne : ensuite, plus aucune allocation.
            for (int which = 0; which < 2; ++which)
            {
                auto& s = get (which);
                float* ins[4] = { in[0].data(), in[1].data(), in[2].data(), in[3].data() };
                float* outs[4] = { out[0].data(), out[1].data(), out[2].data(), out[3].data() };
                s.outputSeek (ins, s.outputSeekLength (1.0f));
                s.process (ins, maxBlock, outs, maxBlock);
                s.reset();
            }
            needsReseed = true;
        }

        /** Entrées d'une instance : la somme (stereo) ou les deux bus (quad). */
        void inputs (int which, float** ins) noexcept
        {
            if (which == 0)
            {
                ins[0] = sum[0].data();
                ins[1] = sum[1].data();
            }
            else
                for (int c = 0; c < 4; ++c)
                    ins[c] = in[(size_t) c].data();
        }
    };

    DeckPlayer::DeckPlayer()
    {
        hotCues.fill (-1.0);
    }

    DeckPlayer::~DeckPlayer() = default;

    void DeckPlayer::prepare (double deviceSampleRate)
    {
        jassert (deviceSampleRate > 0.0);
        deviceRate = deviceSampleRate;
        gainStep = (float) (1.0 / juce::jmax (1.0, declickSeconds * deviceRate));

        if (keyLock == nullptr)
            keyLock = std::make_unique<KeyLock>();
        keyLock->prepare (deviceRate, 512);
        for (auto& v : vocalScratch)
            v.assign (512, 0.0f);
        updateIncrement();
    }

    void DeckPlayer::setTrack (const LoadedTrack* newTrack) noexcept
    {
        track = newTrack;
        stems = nullptr;
        useStems = false;
        trackRate = track != nullptr ? track->info.sampleRate : deviceRate;
        trackLength = track != nullptr ? (double) track->info.lengthInSamples : 0.0;
        playing = previewing = scratching = rampingSpeed = false;
        gain = targetGain = fadeGain = 0.0f;
        position = cuePoint = 0.0;
        speed = nudgeRemaining = 0.0;
        nativeBpm = firstBeat = 0.0;
        hotCues.fill (-1.0);
        loopStart = loopEnd = -1.0;
        looping = false;
        if (keyLock != nullptr)
            keyLock->needsReseed = true;
        updateIncrement();
    }

    void DeckPlayer::setStems (const StemSet* newStems) noexcept
    {
        if (newStems != nullptr && track != nullptr)
            for (int p = 0; p < (newStems->hasDrumParts ? StemSet::numParts : (int) StemSet::count); ++p)
            {
                const auto& buffer = newStems->audio[(size_t) p];
                if (buffer.getNumSamples() < (int) trackLength || buffer.getNumChannels() < 2)
                    return;   // stems incomplets : on garde le morceau d'origine
            }
        stems = newStems;
    }

    void DeckPlayer::setStemGains (const std::array<float, numStems>& gains) noexcept
    {
        partGains = { gains[0], gains[1], gains[2], gains[3], gains[3], gains[3] };
    }

    void DeckPlayer::updateIncrement() noexcept
    {
        increment = tempoRatio * (track != nullptr ? trackRate : deviceRate) / deviceRate;
    }

    void DeckPlayer::setTempoRatio (double ratio) noexcept
    {
        tempoRatio = juce::jlimit (0.0, 4.0, ratio);
        updateIncrement();
    }

    void DeckPlayer::setKeyLock (bool shouldLock) noexcept
    {
        keyLockWanted = shouldLock;
    }

    void DeckPlayer::updateTargetGain() noexcept
    {
        targetGain = (track != nullptr && (playing || previewing || scratching)) ? 1.0f : 0.0f;
    }

    void DeckPlayer::playPause() noexcept
    {
        setPlaying (! playing);
    }

    void DeckPlayer::setPlaying (bool shouldPlay) noexcept
    {
        if (track == nullptr)
            return;
        const bool wasPlaying = playing;
        previewing = false;
        playing = shouldPlay && position < trackLength;
        if (playing && ! wasPlaying && keyLock != nullptr)
            keyLock->needsReseed = true;
        updateTargetGain();
    }

    void DeckPlayer::cueDown() noexcept
    {
        if (track == nullptr)
            return;

        if (playing)
        {
            playing = false;
            jumpTo (cuePoint);
        }
        else
        {
            if (std::abs (position - cuePoint) > 1.0)
                cuePoint = quantize ? snap (position) : position;
            if (std::abs (position - cuePoint) > 1.0)
                position = cuePoint;
            previewing = position < trackLength;
            if (keyLock != nullptr)
                keyLock->needsReseed = true;
        }
        updateTargetGain();
    }

    void DeckPlayer::cueUp() noexcept
    {
        if (! previewing)
            return;
        previewing = false;
        updateTargetGain();
        jumpTo (cuePoint);
    }

    void DeckPlayer::seek (double positionInTrackSamples) noexcept
    {
        if (track == nullptr)
            return;
        jumpTo (juce::jlimit (0.0, trackLength, positionInTrackSamples));
    }

    void DeckPlayer::jumpTo (double newPosition) noexcept
    {
        if (gain > 0.0f)
        {
            fadePosition = position;
            fadeSpeed = juce::jmax (0.0, speed);
            fadeGain = gain;
            gain = 0.0f;
        }
        position = newPosition;
        scratchTarget = newPosition;
        if (keyLock != nullptr)
            keyLock->needsReseed = true;
    }

    // ------------------------------------------------------------------ jog

    void DeckPlayer::setJogTouched (bool touched) noexcept
    {
        if (touched == scratching || track == nullptr)
            return;
        scratching = touched;
        scratchTarget = position;
        if (! touched)
        {
            rampingSpeed = true;   // le moteur reprend (ou freine si le deck est en pause)
            if (keyLock != nullptr)
                keyLock->needsReseed = true;
        }
        updateTargetGain();
    }

    void DeckPlayer::moveJog (double turns) noexcept
    {
        if (track == nullptr || turns == 0.0)
            return;
        const auto amount = turns * secondsPerTurn * trackRate;
        if (scratching)
            scratchTarget += amount;
        else if (isPlaying())
            nudgeRemaining += amount * nudgeShare;
        else
            jumpTo (juce::jlimit (0.0, trackLength, position + amount));
    }

    // ------------------------------------------------------------------ grille, hot cues, boucles

    void DeckPlayer::setBeatgrid (double bpmValue, double firstBeatSamples) noexcept
    {
        nativeBpm = bpmValue > 0.0 ? bpmValue : 0.0;
        firstBeat = firstBeatSamples;
    }

    void DeckPlayer::anchorBeatgrid() noexcept
    {
        if (nativeBpm > 0.0)
            firstBeat = position;
    }

    double DeckPlayer::getSamplesPerBeat() const noexcept
    {
        return nativeBpm > 0.0 ? trackRate * 60.0 / nativeBpm : 0.0;
    }

    double DeckPlayer::beatLength() const noexcept
    {
        // Sans BPM connu, un « temps » vaut 0,5 s (120 BPM).
        return nativeBpm > 0.0 ? getSamplesPerBeat() : trackRate * 0.5;
    }

    double DeckPlayer::getBeats() const noexcept
    {
        return nativeBpm > 0.0 ? (position - firstBeat) / getSamplesPerBeat() : 0.0;
    }

    double DeckPlayer::snap (double where) const noexcept
    {
        if (! quantize || nativeBpm <= 0.0)
            return where;
        const auto spb = getSamplesPerBeat();
        return juce::jlimit (0.0, trackLength, firstBeat + std::round ((where - firstBeat) / spb) * spb);
    }

    void DeckPlayer::hotCue (int index) noexcept
    {
        if (track == nullptr || index < 0 || index >= numHotCues)
            return;
        auto& cue = hotCues[(size_t) index];
        if (cue < 0.0)
        {
            cue = snap (position);
            return;
        }
        if (! playing)
            cuePoint = cue;
        jumpTo (cue);
    }

    void DeckPlayer::setHotCue (int index, double where) noexcept
    {
        if (index >= 0 && index < numHotCues)
            hotCues[(size_t) index] = where < 0.0 ? -1.0 : juce::jlimit (0.0, trackLength, where);
    }

    void DeckPlayer::deleteHotCue (int index) noexcept
    {
        setHotCue (index, -1.0);
    }

    void DeckPlayer::loopIn() noexcept
    {
        if (track == nullptr)
            return;
        loopStart = snap (position);
        loopEnd = -1.0;
        looping = false;
    }

    void DeckPlayer::loopOut() noexcept
    {
        if (track == nullptr || loopStart < 0.0)
            return;
        const auto end = snap (position);
        if (end - loopStart < 0.01 * trackRate)
            return;
        loopEnd = end;
        looping = true;
        if (position >= loopEnd)
            jumpTo (loopStart + std::fmod (position - loopStart, loopEnd - loopStart));
    }

    void DeckPlayer::autoLoop (double beats) noexcept
    {
        if (track == nullptr)
            return;
        if (beats <= 0.0)
        {
            looping = false;
            return;
        }
        const auto spb = beatLength();
        if (! looping)
        {
            auto start = position;
            if (quantize && nativeBpm > 0.0)
                start = firstBeat + std::floor ((position - firstBeat) / spb + 1.0e-6) * spb;
            loopStart = juce::jmax (0.0, start);
        }
        loopEnd = juce::jmin (trackLength, loopStart + beats * spb);
        looping = loopEnd > loopStart;
        if (looping && position >= loopEnd)
            jumpTo (loopStart + std::fmod (position - loopStart, loopEnd - loopStart));
    }

    void DeckPlayer::exitLoop() noexcept
    {
        if (looping)
        {
            looping = false;
            return;
        }
        if (loopStart >= 0.0 && loopEnd > loopStart)   // relance la dernière boucle
        {
            looping = true;
            jumpTo (loopStart);
        }
    }

    void DeckPlayer::resizeLoop (double factor) noexcept
    {
        if (loopStart < 0.0 || loopEnd <= loopStart || factor <= 0.0)
            return;
        const auto newLength = juce::jlimit (beatLength() / 32.0, trackLength, (loopEnd - loopStart) * factor);
        loopEnd = juce::jmin (trackLength, loopStart + newLength);
        if (looping && position >= loopEnd)
            jumpTo (loopStart + std::fmod (position - loopStart, loopEnd - loopStart));
    }

    void DeckPlayer::beatJump (double beats) noexcept
    {
        if (track == nullptr)
            return;
        const auto shift = beats * beatLength();
        if (looping)
        {
            loopStart += shift;
            loopEnd += shift;
            if (loopStart < 0.0 || loopEnd > trackLength)
            {
                loopStart -= shift;
                loopEnd -= shift;
                return;
            }
        }
        jumpTo (juce::jlimit (0.0, trackLength, position + shift));
    }

    // ------------------------------------------------------------------ rendu

    void DeckPlayer::readFrame (double where, float& left, float& right) const noexcept
    {
        float vocalLeft, vocalRight;
        readFrame (where, false, left, right, vocalLeft, vocalRight);
    }

    void DeckPlayer::readFrame (double where, bool separateVocals, float& left, float& right,
                                float& vocalLeft, float& vocalRight) const noexcept
    {
        const auto length = (juce::int64) track->audio.getNumSamples();
        const auto base = (juce::int64) std::floor (where);
        const auto t = (float) (where - (double) base);

        auto cubic = [t] (const float* x)
        {
            const auto c1 = 0.5f * (x[2] - x[0]);
            const auto c2 = x[0] - 2.5f * x[1] + 2.0f * x[2] - 0.5f * x[3];
            const auto c3 = 0.5f * (x[3] - x[0]) + 1.5f * (x[1] - x[2]);
            return ((c3 * t + c2) * t + c1) * t + x[1];
        };

        auto readBuffer = [&] (const juce::AudioBuffer<float>& buffer, float& l, float& r)
        {
            const auto* bl = buffer.getReadPointer (0);
            const auto* br = buffer.getReadPointer (1);
            const auto available = juce::jmin (length, (juce::int64) buffer.getNumSamples());
            float xl[4], xr[4];
            for (int k = 0; k < 4; ++k)
            {
                const auto index = base - 1 + k;
                const bool inside = index >= 0 && index < available;
                xl[k] = inside ? bl[index] : 0.0f;
                xr[k] = inside ? br[index] : 0.0f;
            }
            l = cubic (xl);
            r = cubic (xr);
        };

        vocalLeft = vocalRight = 0.0f;
        if (! useStems)
        {
            readBuffer (track->audio, left, right);
            return;
        }

        left = right = 0.0f;
        const int parts = stems->hasDrumParts ? numParts : numStems;
        for (int p = 0; p < parts; ++p)
        {
            const auto g = partGainsNow[(size_t) p];
            if (g <= 0.0f)
                continue;
            float l, r;
            readBuffer (stems->audio[(size_t) p], l, r);
            if (separateVocals && p == StemSet::vocals)
            {
                vocalLeft = g * l;
                vocalRight = g * r;
            }
            else
            {
                left += g * l;
                right += g * r;
            }
        }
    }

    void DeckPlayer::advanceGain() noexcept
    {
        if (gain < targetGain)
            gain = juce::jmin (targetGain, gain + gainStep);
        else if (gain > targetGain)
            gain = juce::jmax (targetGain, gain - gainStep);
    }

    void DeckPlayer::handleLoopAndEnd() noexcept
    {
        if (looping && speed > 0.0 && position >= loopEnd && loopEnd > loopStart)
            jumpTo (loopStart + std::fmod (position - loopStart, loopEnd - loopStart));

        if (position < 0.0)
        {
            position = 0.0;
            scratchTarget = juce::jmax (0.0, scratchTarget);
        }
        if (position >= trackLength)
        {
            position = trackLength;
            if (! scratching)
            {
                playing = previewing = false;
                gain = targetGain = 0.0f;
                speed = 0.0;
            }
        }
    }

    void DeckPlayer::render (float* left, float* right, int numSamples, bool allowReseed) noexcept
    {
        // Ancienne sortie (un seul bus) : la voix, si elle sort à part, est rajoutée.
        for (int start = 0; start < numSamples; start += 512)
        {
            const auto n = juce::jmin (512, numSamples - start);
            render (left + start, right + start, vocalScratch[0].data(), vocalScratch[1].data(), n, allowReseed);
            allowReseed = allowReseed && ! reseeded;
            juce::FloatVectorOperations::add (left + start, vocalScratch[0].data(), n);
            juce::FloatVectorOperations::add (right + start, vocalScratch[1].data(), n);
        }
    }

    void DeckPlayer::render (float* left, float* right, float* vocalLeft, float* vocalRight, int numSamples,
                             bool allowReseed) noexcept
    {
        reseeded = false;
        if (track == nullptr)
        {
            for (auto* p : { left, right, vocalLeft, vocalRight })
                juce::FloatVectorOperations::clear (p, numSamples);
            split = false;
            return;
        }

        // Stems : gains lissés (≈ 30 ms), et lecture du morceau d'origine quand tout est à 1.
        bool allUnity = true;
        const auto smooth = (float) (1.0 - std::exp (-(double) numSamples / (0.03 * deviceRate)));
        for (size_t p = 0; p < (size_t) numParts; ++p)
        {
            partGainsNow[p] += (partGains[p] - partGainsNow[p]) * smooth;
            if (std::abs (partGainsNow[p] - partGains[p]) < 1.0e-3f)
                partGainsNow[p] = partGains[p];
            allUnity = allUnity && partGainsNow[p] == 1.0f;
        }
        const bool wantSplit = splitWanted && stems != nullptr;
        useStems = stems != nullptr && (! allUnity || wantSplit || split);

        const bool waitingForReseed = keyLock != nullptr && (keyLock->needsReseed || ! keyLock->wasActive) && ! allowReseed;
        const bool keyLocked = keyLockWanted && keyLock != nullptr && ! scratching && ! rampingSpeed && ! waitingForReseed
                               && increment > 0.0 && tempoRatio <= maxKeyLockRatio && tempoRatio >= 1.0 / maxKeyLockRatio
                               && (gain > 0.0f || targetGain > 0.0f) && numSamples <= (int) keyLock->out[0].size();

        if (keyLocked)
            renderKeyLocked (left, right, vocalLeft, vocalRight, numSamples, wantSplit, allowReseed);
        else
        {
            if (keyLock != nullptr && keyLock->wasActive && ! waitingForReseed)
            {
                keyLock->wasActive = false;
                keyLock->needsReseed = true;
            }
            split = wantSplit;
            renderVarispeed (left, right, vocalLeft, vocalRight, numSamples);
        }
    }

    void DeckPlayer::renderVarispeed (float* left, float* right, float* vocalLeft, float* vocalRight, int numSamples) noexcept
    {
        const auto followGain = 1.0 / (scratchFollowSeconds * deviceRate);
        const auto scratchAlpha = 1.0 - std::exp (-1.0 / (scratchSmoothSeconds * deviceRate));
        const auto motorAlpha = 1.0 - std::exp (-1.0 / (motorSeconds * deviceRate));
        const auto maxNudge = maxNudgeSpeed * juce::jmax (0.05, increment);

        for (int i = 0; i < numSamples; ++i)
        {
            advanceGain();

            const auto baseSpeed = (playing || previewing) ? increment : 0.0;
            if (scratching)
                speed += ((scratchTarget - position) * followGain - speed) * scratchAlpha;
            else if (rampingSpeed)
            {
                speed += (baseSpeed - speed) * motorAlpha;
                if (std::abs (baseSpeed - speed) < 1.0e-4)
                {
                    speed = baseSpeed;
                    rampingSpeed = false;
                }
            }
            else
                speed = baseSpeed;

            double extra = 0.0;
            if (nudgeRemaining != 0.0 && ! scratching)
            {
                extra = juce::jlimit (-maxNudge, maxNudge, nudgeRemaining * 0.002);
                if (std::abs (nudgeRemaining) < 0.5)
                    extra = nudgeRemaining;
                nudgeRemaining -= extra;
            }

            float outLeft = 0.0f, outRight = 0.0f, outVocalLeft = 0.0f, outVocalRight = 0.0f;
            if (gain > 0.0f)
            {
                float l, r, vl, vr;
                readFrame (position, split, l, r, vl, vr);
                outLeft += gain * l;
                outRight += gain * r;
                outVocalLeft += gain * vl;
                outVocalRight += gain * vr;
                position += speed + extra;
                handleLoopAndEnd();
            }
            else if (scratching)
            {
                position += speed;
                handleLoopAndEnd();
            }

            if (fadeGain > 0.0f)
            {
                float l, r, vl, vr;
                readFrame (fadePosition, split, l, r, vl, vr);
                outLeft += fadeGain * l;
                outRight += fadeGain * r;
                outVocalLeft += fadeGain * vl;
                outVocalRight += fadeGain * vr;
                fadePosition += fadeSpeed;
                fadeGain = juce::jmax (0.0f, fadeGain - gainStep);
            }

            left[i] = outLeft;
            right[i] = outRight;
            vocalLeft[i] = outVocalLeft;
            vocalRight[i] = outVocalRight;
        }
    }

    void DeckPlayer::renderKeyLocked (float* left, float* right, float* vocalLeft, float* vocalRight, int numSamples,
                                      bool wantSplit, bool allowReseed) noexcept
    {
        auto& k = *keyLock;
        const double step = trackRate / deviceRate;   // échantillons du morceau par échantillon d'entrée
        const auto ratio = tempoRatio;
        const int target = wantSplit ? 1 : 0;

        // Lit des positions du morceau dans les deux bus (instrumental, voix) et leur somme.
        auto feed = [&] (int count, double& from)
        {
            for (int i = 0; i < count; ++i)
            {
                if (looping && loopEnd > loopStart && from >= loopEnd)
                    from = loopStart + std::fmod (from - loopStart, loopEnd - loopStart);
                float l = 0.0f, r = 0.0f, vl = 0.0f, vr = 0.0f;
                if (from < trackLength)
                    readFrame (from, true, l, r, vl, vr);
                const auto index = (size_t) i;
                k.in[0][index] = l;
                k.in[1][index] = r;
                k.in[2][index] = vl;
                k.in[3][index] = vr;
                k.sum[0][index] = l + vl;
                k.sum[1][index] = r + vr;
                from += step;
            }
        };

        float* ins[4];
        if (k.needsReseed || ! k.wasActive)
        {
            k.current = target;
            auto& s = k.get (k.current);
            const auto count = juce::jmin (k.capacity, (int) s.outputSeekLength ((float) ratio));
            k.feedPosition = position;
            feed (count, k.feedPosition);
            k.inputs (k.current, ins);
            s.outputSeek (ins, count);
            k.inputFraction = 0.0;
            k.needsReseed = false;
            k.wasActive = true;
            k.previous = -1;
            reseeded = true;
            speed = increment;
        }

        // Passage d'un bus à deux (ou l'inverse) : la nouvelle instance démarre calée sur l'entrée de
        // l'ancienne, puis les deux sorties se croisent en fondu (≈ 21 ms, puissance constante).
        if (target != k.current && k.previous < 0 && allowReseed && ! reseeded)
        {
            auto& s = k.get (target);
            const auto count = juce::jmin (k.capacity, (int) s.outputSeekLength ((float) ratio));
            double from = k.feedPosition - count * step;
            feed (count, from);
            k.inputs (target, ins);
            s.outputSeek (ins, count);
            k.previous = k.current;
            k.current = target;
            k.fadeDone = 0;
            reseeded = true;
        }
        const auto previous = k.previous;

        // Rattrapage de phase : quelques échantillons d'entrée en plus ou en moins.
        double extraTrack = 0.0;
        if (nudgeRemaining != 0.0)
        {
            const auto maxExtra = maxNudgeSpeed * increment * numSamples;
            extraTrack = juce::jlimit (-maxExtra, maxExtra, nudgeRemaining * 0.002 * numSamples);
            if (std::abs (nudgeRemaining) < 0.5)
                extraTrack = nudgeRemaining;
            nudgeRemaining -= extraTrack;
        }

        const auto wanted = k.inputFraction + numSamples * ratio + extraTrack / step;
        const auto count = juce::jlimit (0, k.capacity, (int) std::floor (wanted));
        k.inputFraction = wanted - count;
        feed (count, k.feedPosition);

        float* outs[4] = { k.out[0].data(), k.out[1].data(), k.out[2].data(), k.out[3].data() };
        k.inputs (k.current, ins);
        k.get (k.current).process (ins, count, outs, numSamples);
        if (previous >= 0)
        {
            float* olds[4] = { k.oldOut[0].data(), k.oldOut[1].data(), k.oldOut[2].data(), k.oldOut[3].data() };
            k.inputs (previous, ins);
            k.get (previous).process (ins, count, olds, numSamples);
        }
        split = k.current == 1;

        // Fondu : les deux Stretch ne sont pas en phase. Le gain du fondu tient compte de leur
        // ressemblance (corrélation) pour garder le même niveau : linéaire si les deux sorties se
        // ressemblent, à puissance constante si elles sont indépendantes.
        float correlation = 0.0f;
        if (previous >= 0)
        {
            double dot = 0.0, oldEnergy = 0.0, newEnergy = 0.0;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < numSamples; ++i)
                {
                    const auto index = (size_t) i;
                    const auto n = k.out[(size_t) c][index] + (k.current == 1 ? k.out[(size_t) c + 2][index] : 0.0f);
                    const auto o = k.oldOut[(size_t) c][index] + (previous == 1 ? k.oldOut[(size_t) c + 2][index] : 0.0f);
                    dot += (double) n * o;
                    oldEnergy += (double) o * o;
                    newEnergy += (double) n * n;
                }
            correlation = (float) juce::jlimit (-0.5, 1.0, dot / std::sqrt (oldEnergy * newEnergy + 1.0e-20));
        }

        // La position entendue avance comme sans Key Lock ; le Stretch, lui, lit en avance.
        speed = increment;
        for (int i = 0; i < numSamples; ++i)
        {
            advanceGain();
            const auto index = (size_t) i;
            float l = k.out[0][index], r = k.out[1][index];
            float vl = split ? k.out[2][index] : 0.0f, vr = split ? k.out[3][index] : 0.0f;
            if (previous >= 0)
            {
                const auto x = juce::jmin (1.0f, (float) (k.fadeDone + i + 1) / (float) KeyLock::fadeLength);
                const auto norm = 1.0f / std::sqrt (juce::jmax (0.25f, x * x + (1.0f - x) * (1.0f - x) + 2.0f * x * (1.0f - x) * correlation));
                const auto w = x * norm, wOld = (1.0f - x) * norm;
                const bool oldSplit = previous == 1;
                l = l * w + k.oldOut[0][index] * wOld;
                r = r * w + k.oldOut[1][index] * wOld;
                vl = vl * w + (oldSplit ? k.oldOut[2][index] : 0.0f) * wOld;
                vr = vr * w + (oldSplit ? k.oldOut[3][index] : 0.0f) * wOld;
            }

            float outLeft = gain * l, outRight = gain * r, outVocalLeft = gain * vl, outVocalRight = gain * vr;

            if (gain > 0.0f)
            {
                position += increment + extraTrack / numSamples;
                if (looping && loopEnd > loopStart && position >= loopEnd)
                    position = loopStart + std::fmod (position - loopStart, loopEnd - loopStart);
                if (position >= trackLength)
                {
                    position = trackLength;
                    playing = previewing = false;
                    targetGain = 0.0f;
                }
            }

            if (fadeGain > 0.0f)
            {
                float fl, fr, fvl, fvr;
                readFrame (fadePosition, split, fl, fr, fvl, fvr);
                outLeft += fadeGain * fl;
                outRight += fadeGain * fr;
                outVocalLeft += fadeGain * fvl;
                outVocalRight += fadeGain * fvr;
                fadePosition += fadeSpeed;
                fadeGain = juce::jmax (0.0f, fadeGain - gainStep);
            }

            left[i] = outLeft;
            right[i] = outRight;
            vocalLeft[i] = outVocalLeft;
            vocalRight[i] = outVocalRight;
        }

        if (previous >= 0)
        {
            k.fadeDone += numSamples;
            if (k.fadeDone >= KeyLock::fadeLength)
                k.previous = -1;
        }
    }
}
