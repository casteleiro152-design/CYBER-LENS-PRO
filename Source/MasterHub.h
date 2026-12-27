#pragma once

#include "MixLensCommon.h"
#include "ConflictDetector.h"
#include "CommunicationManager.h"

namespace MixLens
{
    struct MasterHubParams
    {
        bool unmaskEnabled = true;
        UnmaskMode unmaskMode = UnmaskMode::DynamicEQ;
        PriorityProfile priorityProfile = PriorityProfile::VocalPriority;
        uint64_t customPriorityTrackId = 0;
        float amountDb = -3.8f;
        float sensitivity = 0.7f;
        float rangeOctaves = 2.1f;
        float speedMs = 120.0f;
    };

    class MasterHub
    {
    public:
        MasterHub();
        ~MasterHub();

        void setInstanceId(uint64_t newId) noexcept;
        void activateHub() noexcept;
        void deactivateHub() noexcept;

        // Called periodically from message/timer thread (not audio thread) to analyze & dispatch
        void updateAnalysisAndDispatch(const MasterHubParams& params);

        bool isDuplicateHub() const noexcept { return duplicateDetected.load(std::memory_order_relaxed); }

        const HubAnalysisSnapshot& getSnapshot() const noexcept { return snapshot; }
        int getTrackCount() const noexcept { return currentTrackCount; }
        const std::array<TrackTelemetry, kMaxTracks>& getTracks() const noexcept { return collectedTracks; }

        void setTrackExcluded(uint64_t trackId, bool excluded);
        bool isTrackExcluded(uint64_t trackId) const;

    private:
        uint64_t resolvePriorityTrackId(const MasterHubParams& params) const noexcept;

        uint64_t instanceId = 0;
        bool registered = false;
        std::atomic<bool> duplicateDetected { false };

        ConflictDetector detector;
        std::array<TrackTelemetry, kMaxTracks> collectedTracks {};
        std::array<int, kMaxTracks> slotMap {};
        std::array<CorrectionCommand, kMaxTracks> generatedCommands {};
        int currentTrackCount = 0;
        HubAnalysisSnapshot snapshot {};

        std::array<uint64_t, kMaxTracks> excludedIds {};
        int excludedCount = 0;

        // End-of-track global EQ profiling state
        bool sessionActive = false;
        int silentTicks = 0;
        int sessionFrames = 0;
        std::array<double, kNumBands> sessionBandHeatSum {};
        char lastTopTrackName[64] = { 0 };
        double sessionMaxCutSum = 0.0;
        bool hasFinalSummary = false;
        char finalSummaryBuf[160] = { 0 };
    };
}
