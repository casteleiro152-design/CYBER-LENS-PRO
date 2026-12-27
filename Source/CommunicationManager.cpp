#include "CommunicationManager.h"

namespace MixLens
{
    static constexpr uint64_t kTrackStaleTimeoutMs = 2500;

    static bool isTimestampStale(uint64_t lastMs, uint64_t nowMs) noexcept
    {
        if (lastMs == 0)
            return false;
        return (nowMs >= lastMs) && ((nowMs - lastMs) > kTrackStaleTimeoutMs);
    }

    CommunicationManager& CommunicationManager::getInstance() noexcept
    {
        static CommunicationManager instance;
        return instance;
    }

    uint64_t CommunicationManager::generateUniqueInstanceId() noexcept
    {
        return nextInstanceId.fetch_add(1, std::memory_order_relaxed);
    }

    void CommunicationManager::purgeStaleTrackSlots() noexcept
    {
        const uint64_t now = static_cast<uint64_t>(juce::Time::getMillisecondCounter());
        for (int i = 0; i < kMaxTracks; ++i)
        {
            auto& slot = slots[static_cast<size_t>(i)];
            if (!slot.occupied.load(std::memory_order_acquire))
                continue;

            const int readIdx = slot.telemetryReadIdx.load(std::memory_order_acquire);
            const uint64_t lastMs = slot.telemetryBuf[readIdx].lastHeartbeatMs;
            if (isTimestampStale(lastMs, now))
            {
                slot.instanceId.store(0, std::memory_order_release);
                slot.occupied.store(false, std::memory_order_release);
            }
        }
    }

    int CommunicationManager::registerTrackNode(uint64_t instanceId) noexcept
    {
        purgeStaleTrackSlots();
        const uint64_t now = static_cast<uint64_t>(juce::Time::getMillisecondCounter());
        for (int i = 0; i < kMaxTracks; ++i)
        {
            bool expected = false;
            if (slots[static_cast<size_t>(i)].occupied.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
            {
                slots[static_cast<size_t>(i)].instanceId.store(instanceId, std::memory_order_release);
                slots[static_cast<size_t>(i)].telemetryBuf[0] = TrackTelemetry {};
                slots[static_cast<size_t>(i)].telemetryBuf[1] = TrackTelemetry {};
                slots[static_cast<size_t>(i)].telemetryBuf[0].instanceId = instanceId;
                slots[static_cast<size_t>(i)].telemetryBuf[1].instanceId = instanceId;
                slots[static_cast<size_t>(i)].telemetryBuf[0].lastHeartbeatMs = now;
                slots[static_cast<size_t>(i)].telemetryBuf[1].lastHeartbeatMs = now;
                slots[static_cast<size_t>(i)].commandBuf[0] = CorrectionCommand {};
                slots[static_cast<size_t>(i)].commandBuf[1] = CorrectionCommand {};
                return i;
            }
        }
        return -1;
    }

    void CommunicationManager::unregisterTrackNode(int slotIndex, uint64_t instanceId) noexcept
    {
        if (slotIndex < 0 || slotIndex >= kMaxTracks)
            return;

        auto& slot = slots[static_cast<size_t>(slotIndex)];
        if (slot.instanceId.load(std::memory_order_acquire) == instanceId)
        {
            slot.instanceId.store(0, std::memory_order_release);
            slot.occupied.store(false, std::memory_order_release);
        }
    }

    void CommunicationManager::publishTelemetry(int slotIndex, const TrackTelemetry& telemetry) noexcept
    {
        if (slotIndex < 0 || slotIndex >= kMaxTracks)
            return;

        auto& slot = slots[static_cast<size_t>(slotIndex)];
        const int writeIdx = 1 - slot.telemetryReadIdx.load(std::memory_order_relaxed);
        slot.telemetryBuf[writeIdx] = telemetry;
        slot.telemetryReadIdx.store(writeIdx, std::memory_order_release);
    }

    bool CommunicationManager::readCommand(int slotIndex, CorrectionCommand& outCommand) const noexcept
    {
        if (slotIndex < 0 || slotIndex >= kMaxTracks)
            return false;

        if (!isMasterHubActive())
            return false;

        const auto& slot = slots[static_cast<size_t>(slotIndex)];
        const int readIdx = slot.commandReadIdx.load(std::memory_order_acquire);
        outCommand = slot.commandBuf[readIdx];
        return true;
    }

    bool CommunicationManager::registerMasterHub(uint64_t hubInstanceId) noexcept
    {
        uint64_t expected = 0;
        if (activeMasterHubId.compare_exchange_strong(expected, hubInstanceId, std::memory_order_acq_rel))
        {
            masterHubHeartbeatMs.store(static_cast<uint64_t>(juce::Time::getMillisecondCounter()), std::memory_order_release);
            return true;
        }
        return activeMasterHubId.load(std::memory_order_acquire) == hubInstanceId;
    }

    void CommunicationManager::unregisterMasterHub(uint64_t hubInstanceId) noexcept
    {
        uint64_t expected = hubInstanceId;
        activeMasterHubId.compare_exchange_strong(expected, 0, std::memory_order_acq_rel);
    }

    bool CommunicationManager::isMasterHubActive() const noexcept
    {
        const uint64_t hubId = activeMasterHubId.load(std::memory_order_acquire);
        if (hubId == 0)
            return false;

        const uint64_t now = static_cast<uint64_t>(juce::Time::getMillisecondCounter());
        const uint64_t last = masterHubHeartbeatMs.load(std::memory_order_acquire);
        return (now >= last) ? ((now - last) < 3000) : true;
    }

    bool CommunicationManager::isDuplicateMasterHub(uint64_t hubInstanceId) const noexcept
    {
        const uint64_t hubId = activeMasterHubId.load(std::memory_order_acquire);
        return hubId != 0 && hubId != hubInstanceId;
    }

    void CommunicationManager::updateHubHeartbeat(uint64_t hubInstanceId) noexcept
    {
        if (activeMasterHubId.load(std::memory_order_acquire) == hubInstanceId)
            masterHubHeartbeatMs.store(static_cast<uint64_t>(juce::Time::getMillisecondCounter()), std::memory_order_release);
    }

    int CommunicationManager::collectActiveTrackTelemetries(std::array<TrackTelemetry, kMaxTracks>& outTracks,
                                                            std::array<int, kMaxTracks>& outSlotMap) const noexcept
    {
        const uint64_t now = static_cast<uint64_t>(juce::Time::getMillisecondCounter());
        int count = 0;
        for (int i = 0; i < kMaxTracks; ++i)
        {
            const auto& slot = slots[static_cast<size_t>(i)];
            if (!slot.occupied.load(std::memory_order_acquire))
                continue;

            const int readIdx = slot.telemetryReadIdx.load(std::memory_order_acquire);
            const auto& tel = slot.telemetryBuf[readIdx];
            if (isTimestampStale(tel.lastHeartbeatMs, now))
                continue;

            outTracks[static_cast<size_t>(count)] = tel;
            outSlotMap[static_cast<size_t>(count)] = i;
            ++count;
        }
        return count;
    }

    void CommunicationManager::dispatchCommand(int slotIndex, const CorrectionCommand& cmd) noexcept
    {
        if (slotIndex < 0 || slotIndex >= kMaxTracks)
            return;

        auto& slot = slots[static_cast<size_t>(slotIndex)];
        const int writeIdx = 1 - slot.commandReadIdx.load(std::memory_order_relaxed);
        slot.commandBuf[writeIdx] = cmd;
        slot.commandReadIdx.store(writeIdx, std::memory_order_release);
    }

    void CommunicationManager::resetAllForTests() noexcept
    {
        for (auto& slot : slots)
        {
            slot.occupied.store(false, std::memory_order_release);
            slot.instanceId.store(0, std::memory_order_release);
            slot.telemetryReadIdx.store(0, std::memory_order_release);
            slot.commandReadIdx.store(0, std::memory_order_release);
        }
        activeMasterHubId.store(0, std::memory_order_release);
        masterHubHeartbeatMs.store(0, std::memory_order_release);
    }
}
