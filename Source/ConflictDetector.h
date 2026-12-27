#pragma once

#include "MixLensCommon.h"
#include <vector>

namespace MixLens
{
    class ConflictDetector
    {
    public:
        ConflictDetector();
        void reset() noexcept;

        // Analyzes active tracks against priority track and produces snapshot + per-track correction commands
        void analyze(const std::array<TrackTelemetry, kMaxTracks>& tracks,
                     int trackCount,
                     uint64_t priorityTrackId,
                     bool unmaskEnabled,
                     UnmaskMode unmaskMode,
                     float maxReductionDb,
                     float sensitivity,
                     float rangeOctaves,
                     float attackMs,
                     float releaseMs,
                     HubAnalysisSnapshot& outSnapshot,
                     std::array<CorrectionCommand, kMaxTracks>& outCommands) noexcept;

    private:
        static float perceptualWeight(float freqHz) noexcept;
        std::array<std::array<float, kNumBands>, kMaxTracks> persistenceMatrix {};
    };
}
