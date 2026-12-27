#include "MasterHub.h"

namespace MixLens
{
    MasterHub::MasterHub() = default;

    MasterHub::~MasterHub()
    {
        deactivateHub();
    }

    void MasterHub::setInstanceId(uint64_t newId) noexcept
    {
        if (instanceId == newId)
            return;
        const bool wasReg = registered;
        deactivateHub();
        instanceId = newId;
        if (wasReg)
            activateHub();
    }

    void MasterHub::activateHub() noexcept
    {
        if (instanceId == 0)
            return;

        auto& comm = CommunicationManager::getInstance();
        if (comm.registerMasterHub(instanceId))
        {
            registered = true;
            duplicateDetected.store(false, std::memory_order_relaxed);
        }
        else
        {
            registered = false;
            duplicateDetected.store(comm.isDuplicateMasterHub(instanceId), std::memory_order_relaxed);
        }
    }

    void MasterHub::deactivateHub() noexcept
    {
        if (registered && instanceId != 0)
            CommunicationManager::getInstance().unregisterMasterHub(instanceId);
        registered = false;
        duplicateDetected.store(false, std::memory_order_relaxed);
    }

    void MasterHub::setTrackExcluded(uint64_t trackId, bool excluded)
    {
        if (excluded)
        {
            if (!isTrackExcluded(trackId) && excludedCount < kMaxTracks)
                excludedIds[static_cast<size_t>(excludedCount++)] = trackId;
        }
        else
        {
            for (int i = 0; i < excludedCount; ++i)
            {
                if (excludedIds[static_cast<size_t>(i)] == trackId)
                {
                    excludedIds[static_cast<size_t>(i)] = excludedIds[static_cast<size_t>(--excludedCount)];
                    break;
                }
            }
        }
    }

    bool MasterHub::isTrackExcluded(uint64_t trackId) const
    {
        for (int i = 0; i < excludedCount; ++i)
            if (excludedIds[static_cast<size_t>(i)] == trackId)
                return true;
        return false;
    }

    uint64_t MasterHub::resolvePriorityTrackId(const MasterHubParams& params) const noexcept
    {
        if (params.priorityProfile == PriorityProfile::CustomPriority && params.customPriorityTrackId != 0)
            return params.customPriorityTrackId;

        TrackRole desiredRole = TrackRole::Vocal;
        switch (params.priorityProfile)
        {
            case PriorityProfile::VocalPriority: desiredRole = TrackRole::Vocal; break;
            case PriorityProfile::BassPriority:  desiredRole = TrackRole::Bass; break;
            case PriorityProfile::KickPriority:  desiredRole = TrackRole::Kick; break;
            case PriorityProfile::SnarePriority: desiredRole = TrackRole::Snare; break;
            case PriorityProfile::CustomPriority:
            default:                             desiredRole = TrackRole::Vocal; break;
        }

        for (int i = 0; i < currentTrackCount; ++i)
        {
            if (collectedTracks[static_cast<size_t>(i)].role == desiredRole)
                return collectedTracks[static_cast<size_t>(i)].instanceId;
        }

        return (currentTrackCount > 0) ? collectedTracks[0].instanceId : 0;
    }

    void MasterHub::updateAnalysisAndDispatch(const MasterHubParams& params)
    {
        auto& comm = CommunicationManager::getInstance();

        if (!registered)
            activateHub();

        if (!registered)
        {
            snapshot.duplicateHubDetected = true;
            return;
        }

        comm.updateHubHeartbeat(instanceId);
        comm.purgeStaleTrackSlots();
        currentTrackCount = comm.collectActiveTrackTelemetries(collectedTracks, slotMap);

        // Apply Hub-side exclusion flags
        for (int i = 0; i < currentTrackCount; ++i)
        {
            if (isTrackExcluded(collectedTracks[static_cast<size_t>(i)].instanceId))
                collectedTracks[static_cast<size_t>(i)].excluded = true;
        }

        const uint64_t prioId = resolvePriorityTrackId(params);
        const float attackMs = std::clamp(params.speedMs * 0.25f, 10.0f, 80.0f);
        const float releaseMs = std::clamp(params.speedMs, 30.0f, 500.0f);

        detector.analyze(collectedTracks,
                         currentTrackCount,
                         prioId,
                         params.unmaskEnabled,
                         params.unmaskMode,
                         params.amountDb,
                         params.sensitivity,
                         params.rangeOctaves,
                         attackMs,
                         releaseMs,
                         snapshot,
                         generatedCommands);

        snapshot.duplicateHubDetected = false;

        // End-of-track global EQ session profiling (resets cleanly on every new playback)
        bool anyAudioActive = false;
        for (int i = 0; i < currentTrackCount; ++i)
        {
            if (collectedTracks[static_cast<size_t>(i)].rmsDb > -48.0f)
            {
                anyAudioActive = true;
                break;
            }
        }

        if (anyAudioActive)
        {
            if (!sessionActive)
            {
                sessionActive = true;
                sessionFrames = 0;
                sessionBandHeatSum.fill(0.0);
                sessionMaxCutSum = 0.0;
                std::memset(lastTopTrackName, 0, sizeof(lastTopTrackName));
            }
            silentTicks = 0;
            ++sessionFrames;
            for (int b = 0; b < kNumBands; ++b)
                sessionBandHeatSum[static_cast<size_t>(b)] += static_cast<double>(snapshot.conflictHeatmap[static_cast<size_t>(b)]);
            sessionMaxCutSum += static_cast<double>(std::abs(snapshot.totalUnmaskDb));
            if (snapshot.topConflicts[0].valid)
                std::strncpy(lastTopTrackName, snapshot.topConflicts[0].competingName, sizeof(lastTopTrackName) - 1);
        }
        else if (sessionActive)
        {
            ++silentTicks;
            if (silentTicks >= 18) // ~0.6s of silence -> playback stopped
            {
                sessionActive = false;
                if (sessionFrames >= 15)
                {
                    int worstBand = 0;
                    double worstAvg = 0.0;
                    for (int b = 0; b < kNumBands; ++b)
                    {
                        const double avg = sessionBandHeatSum[static_cast<size_t>(b)] / static_cast<double>(sessionFrames);
                        if (avg > worstAvg)
                        {
                            worstAvg = avg;
                            worstBand = b;
                        }
                    }

                    const float freq = bandIndexToFreq(worstBand);
                    const juce::String freqStr = (freq >= 1000.0f)
                        ? (juce::String(freq / 1000.0f, 1) + " kHz")
                        : (juce::String(static_cast<int>(std::round(freq))) + " Hz");

                    juce::String msg;
                    if (worstAvg > 0.15)
                    {
                        const float avgCut = std::clamp(static_cast<float>(sessionMaxCutSum / static_cast<double>(sessionFrames)), 1.0f, 6.0f);
                        const juce::String target = (lastTopTrackName[0] != 0) ? juce::String::fromUTF8(lastTopTrackName) : juce::String("Pista");
                        msg = "Final EQ: -" + juce::String(avgCut, 1) + " dB @ " + freqStr + " en " + target;
                    }
                    else
                    {
                        msg = "Final EQ: Mezcla limpia, sin conflictos criticos";
                    }

                    std::memset(finalSummaryBuf, 0, sizeof(finalSummaryBuf));
                    std::strncpy(finalSummaryBuf, msg.toRawUTF8(), sizeof(finalSummaryBuf) - 1);
                    hasFinalSummary = true;
                }
            }
        }

        snapshot.hasSessionSummary = hasFinalSummary;
        if (hasFinalSummary)
            std::memcpy(snapshot.sessionSummary, finalSummaryBuf, sizeof(snapshot.sessionSummary));

        for (int i = 0; i < currentTrackCount; ++i)
            comm.dispatchCommand(slotMap[static_cast<size_t>(i)], generatedCommands[static_cast<size_t>(i)]);
    }
}
