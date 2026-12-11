// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "BPMEngine/BpmMath.h"

#include <algorithm>

namespace docdj
{
    namespace bpm
    {
        double clean (double value) noexcept
        {
            if (! (value > 0.0))
                return 0.0;
            return std::round (std::clamp (value, minBpm, maxBpm) * 100.0) / 100.0;
        }

        SyncTarget findSyncTarget (double masterBpm, double nativeBpm, double rangePercent) noexcept
        {
            SyncTarget result;
            if (! (masterBpm > 0.0 && nativeBpm > 0.0))
                return result;

            const double limit = std::abs (rangePercent) / 100.0 + 1.0e-9;
            for (const double multiplier : { 1.0, 0.5, 2.0 })
            {
                const auto ratio = masterBpm * multiplier / nativeBpm;
                if (std::abs (ratio - 1.0) <= limit)
                    return { true, ratio, multiplier };
            }
            return result;
        }
    }

    double TapTempo::tap (double now) noexcept
    {
        if (lastTap >= 0.0)
        {
            const auto interval = now - lastTap;
            double average = 0.0;
            for (int i = 0; i < numIntervals; ++i)
                average += intervals[(size_t) i];
            average = numIntervals > 0 ? average / numIntervals : interval;

            if (interval <= 0.0 || interval > resetAfterSeconds
                || (numIntervals >= 2 && std::abs (interval - average) > 0.3 * average))
            {
                reset();
            }
            else
            {
                intervals[(size_t) next] = interval;
                next = (next + 1) % maxIntervals;
                numIntervals = std::min (numIntervals + 1, maxIntervals);
            }
        }

        lastTap = now;
        ++taps;

        if (numIntervals == 0)
            return currentBpm = 0.0;

        double sum = 0.0;
        for (int i = 0; i < numIntervals; ++i)
            sum += intervals[(size_t) i];
        currentBpm = bpm::clean (60.0 * numIntervals / sum);
        return currentBpm;
    }

    void TapTempo::reset() noexcept
    {
        numIntervals = next = taps = 0;
        lastTap = -1.0;
        currentBpm = 0.0;
    }
}
