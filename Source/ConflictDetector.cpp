#include "ConflictDetector.h"

namespace MixLens
{
    ConflictDetector::ConflictDetector()
    {
        reset();
    }

    void ConflictDetector::reset() noexcept
    {
        for (auto& row : persistenceMatrix)
            row.fill(0.0f);
    }

    float ConflictDetector::perceptualWeight(float freqHz) noexcept
    {
        // Emphasize vocal intelligibility / presence region (800 Hz - 5 kHz) and low-end mud (60 - 250 Hz)
        if (freqHz >= 800.0f && freqHz <= 5000.0f) return 1.25f;
        if (freqHz >= 250.0f && freqHz < 800.0f)   return 1.05f;
        if (freqHz >= 50.0f && freqHz < 250.0f)    return 1.10f;
        return 0.75f;
    }

    void ConflictDetector::analyze(const std::array<TrackTelemetry, kMaxTracks>& tracks,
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
                                   std::array<CorrectionCommand, kMaxTracks>& outCommands) noexcept
    {
        outSnapshot = HubAnalysisSnapshot {};
        outSnapshot.connectedTracks = trackCount;
        outSnapshot.conflictHeatmap.fill(0.0f);

        for (int i = 0; i < kMaxTracks; ++i)
            outCommands[static_cast<size_t>(i)] = CorrectionCommand {};

        if (trackCount <= 0)
            return;

        // Locate priority track index
        int prioIdx = -1;
        for (int i = 0; i < trackCount; ++i)
        {
            if (tracks[static_cast<size_t>(i)].instanceId == priorityTrackId)
            {
                prioIdx = i;
                break;
            }
        }
        if (prioIdx < 0)
            prioIdx = 0;

        const auto& prioTrack = tracks[static_cast<size_t>(prioIdx)];
        const bool prioActive = prioTrack.rmsDb > -52.0f;

        std::array<ConflictInfo, kMaxTracks> candidates {};
        int candidateCount = 0;
        float sumUnmaskDb = 0.0f;
        int suggestionCount = 0;

        for (int i = 0; i < trackCount; ++i)
        {
            const auto& comp = tracks[static_cast<size_t>(i)];
            auto& cmd = outCommands[static_cast<size_t>(i)];
            cmd.mode = unmaskMode;
            cmd.globalAmountDb = maxReductionDb;
            cmd.sensitivity = sensitivity;
            cmd.rangeOctaves = rangeOctaves;
            cmd.attackMs = attackMs;
            cmd.releaseMs = releaseMs;
            cmd.timestampMs = static_cast<uint64_t>(juce::Time::getMillisecondCounter());

            if (i == prioIdx || comp.excluded || comp.bypassed)
            {
                cmd.enabled = false;
                continue;
            }

            const bool compActive = comp.rmsDb > -54.0f;
            float bestBandScore = 0.0f;
            int bestBandIdx = 0;
            int conflictLowBand = kNumBands - 1;
            int conflictHighBand = 0;
            float totalMaskingEnergy = 0.0f;

            // Track up to 4 distinct peak conflict bands for dynamic EQ
            struct PeakBand { int band; float score; };
            std::array<PeakBand, kMaxDynamicBands> topBands {};

            for (int b = 0; b < kNumBands; ++b)
            {
                const float pDb = prioTrack.spectrumDb[static_cast<size_t>(b)];
                const float cDb = comp.spectrumDb[static_cast<size_t>(b)];
                const float freq = bandIndexToFreq(b);

                float instantMask = 0.0f;
                if (prioActive && compActive && pDb > -54.0f && cDb > -54.0f)
                {
                    const float levelDiff = std::abs(pDb - cDb);
                    // Only count as conflict if competing energy is within 18 dB of priority
                    const float proximity = std::clamp(1.0f - (levelDiff / 18.0f), 0.0f, 1.0f);
                    const float combinedLevel = std::clamp(((std::min(pDb, cDb) - kMinDb) / 54.0f), 0.0f, 1.0f);
                    instantMask = proximity * combinedLevel * perceptualWeight(freq) * (0.5f + 0.8f * sensitivity);
                }

                // Temporal persistence filter
                float& persist = persistenceMatrix[static_cast<size_t>(i)][static_cast<size_t>(b)];
                persist = 0.72f * persist + 0.28f * std::clamp(instantMask, 0.0f, 1.0f);

                outSnapshot.conflictHeatmap[static_cast<size_t>(b)] =
                    std::max(outSnapshot.conflictHeatmap[static_cast<size_t>(b)], persist);

                if (persist > 0.25f)
                {
                    conflictLowBand = std::min(conflictLowBand, b);
                    conflictHighBand = std::max(conflictHighBand, b);
                    totalMaskingEnergy += persist;
                }

                if (persist > bestBandScore)
                {
                    bestBandScore = persist;
                    bestBandIdx = b;
                }

                // Collect spaced peaks for dynamic EQ bands
                if (persist > 0.22f)
                {
                    int minSlot = 0;
                    for (int k = 1; k < kMaxDynamicBands; ++k)
                        if (topBands[static_cast<size_t>(k)].score < topBands[static_cast<size_t>(minSlot)].score)
                            minSlot = k;

                    bool tooClose = false;
                    for (int k = 0; k < kMaxDynamicBands; ++k)
                        if (topBands[static_cast<size_t>(k)].score > 0.0f && std::abs(topBands[static_cast<size_t>(k)].band - b) < 8)
                            tooClose = true;

                    if (!tooClose && persist > topBands[static_cast<size_t>(minSlot)].score)
                        topBands[static_cast<size_t>(minSlot)] = { b, persist };
                }
            }

            // Build correction command for this competing track
            if (unmaskEnabled && bestBandScore > 0.18f)
            {
                cmd.enabled = true;
                const float qVal = std::clamp(3.2f / std::max(0.5f, rangeOctaves), 0.6f, 4.5f);
                float trackDeepestCut = 0.0f;

                for (int k = 0; k < kMaxDynamicBands; ++k)
                {
                    if (topBands[static_cast<size_t>(k)].score > 0.18f)
                    {
                        auto& bc = cmd.bands[static_cast<size_t>(k)];
                        bc.active = true;
                        bc.freqHz = bandIndexToFreq(topBands[static_cast<size_t>(k)].band);
                        bc.q = qVal;
                        bc.targetReductionDb = maxReductionDb * std::clamp(topBands[static_cast<size_t>(k)].score, 0.0f, 1.0f);
                        trackDeepestCut = std::min(trackDeepestCut, bc.targetReductionDb);
                    }
                }

                cmd.duckGainDb = maxReductionDb * 0.65f * std::clamp(bestBandScore, 0.0f, 1.0f);
                sumUnmaskDb = std::min(sumUnmaskDb, std::min(trackDeepestCut, cmd.duckGainDb));
            }
            else
            {
                cmd.enabled = false;
            }

            // Record conflict candidate if score is meaningful or phase correlation is negative
            const bool phaseProblem = comp.phaseCorrelation < 0.0f && compActive;
            if (bestBandScore > 0.18f || phaseProblem)
            {
                auto& ci = candidates[static_cast<size_t>(candidateCount++)];
                ci.valid = true;
                ci.priorityTrackId = prioTrack.instanceId;
                ci.competingTrackId = comp.instanceId;
                std::strncpy(ci.priorityName, prioTrack.trackName, sizeof(ci.priorityName) - 1);
                std::strncpy(ci.competingName, comp.trackName, sizeof(ci.competingName) - 1);

                const float scorePct = phaseProblem
                                           ? std::max(bestBandScore * 100.0f, (1.0f - comp.phaseCorrelation) * 45.0f)
                                           : std::clamp(bestBandScore * 100.0f, 0.0f, 99.0f);

                ci.heuristicScorePct = scorePct;
                ci.isPhaseIssue = phaseProblem && (bestBandScore < 0.35f);
                ci.centerFreqHz = bandIndexToFreq(bestBandIdx);
                ci.lowFreqHz = (conflictLowBand <= conflictHighBand) ? bandIndexToFreq(conflictLowBand) : ci.centerFreqHz * 0.8f;
                ci.highFreqHz = (conflictLowBand <= conflictHighBand) ? bandIndexToFreq(conflictHighBand) : ci.centerFreqHz * 1.25f;
                ci.suggestedCutDb = std::clamp(maxReductionDb * (scorePct / 100.0f), -6.0f, -1.0f);
                ci.suggestedQ = 1.4f;

                if (scorePct >= 60.0f)
                {
                    ci.severity = ConflictSeverity::High;
                    outSnapshot.highConflicts++;
                }
                else if (scorePct >= 35.0f)
                {
                    ci.severity = ConflictSeverity::Medium;
                    outSnapshot.mediumConflicts++;
                }
                else
                {
                    ci.severity = ConflictSeverity::Low;
                }
            }
        }

        // Sort candidates descending by heuristicScorePct
        std::sort(candidates.begin(), candidates.begin() + candidateCount,
                  [](const ConflictInfo& a, const ConflictInfo& b)
                  {
                      return a.heuristicScorePct > b.heuristicScorePct;
                  });

        const int topCount = std::min(candidateCount, kMaxTopConflicts);
        for (int i = 0; i < topCount; ++i)
        {
            outSnapshot.topConflicts[static_cast<size_t>(i)] = candidates[static_cast<size_t>(i)];

            if (suggestionCount < 3)
            {
                auto& sg = outSnapshot.suggestions[static_cast<size_t>(suggestionCount++)];
                sg.valid = true;
                sg.targetTrackId = candidates[static_cast<size_t>(i)].competingTrackId;
                std::strncpy(sg.targetTrackName, candidates[static_cast<size_t>(i)].competingName, sizeof(sg.targetTrackName) - 1);
                sg.freqHz = candidates[static_cast<size_t>(i)].centerFreqHz;
                sg.gainDb = candidates[static_cast<size_t>(i)].suggestedCutDb;
                sg.q = candidates[static_cast<size_t>(i)].suggestedQ;
                sg.isHighPass = false;
            }
        }

        // Add an HPF suggestion if there are competing non-bass tracks
        if (suggestionCount < 4 && topCount > 0)
        {
            auto& sg = outSnapshot.suggestions[static_cast<size_t>(suggestionCount++)];
            sg.valid = true;
            sg.targetTrackId = candidates[0].competingTrackId;
            std::strncpy(sg.targetTrackName, candidates[0].competingName, sizeof(sg.targetTrackName) - 1);
            sg.freqHz = 90.0f;
            sg.gainDb = 0.0f;
            sg.q = 0.707f;
            sg.isHighPass = true;
        }

        outSnapshot.totalUnmaskDb = sumUnmaskDb;
    }
}
