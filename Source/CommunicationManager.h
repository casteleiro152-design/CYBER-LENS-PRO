#pragma once

#include "MixLensCommon.h"

namespace MixLens
{
    // Lock-free double-buffered slot for audio-thread safe IPC inside the DAW process
    struct TrackSlot
    {
        std::atomic<bool> occupied { false };
        std::atomic<uint64_t> instanceId { 0 };
        std::atomic<int> telemetryReadIdx { 0 };
        TrackTelemetry telemetryBuf[2] {};

        std::atomic<int> commandReadIdx { 0 };
        CorrectionCommand commandBuf[2] {};
    };

    class CommunicationManager
    {
    public:
        static CommunicationManager& getInstance() noexcept;

        uint64_t generateUniqueInstanceId() noexcept;

        // Track Node registration (returns slot index 0..kMaxTracks-1, or -1 if full)
        int registerTrackNode(uint64_t instanceId) noexcept;
        void unregisterTrackNode(int slotIndex, uint64_t instanceId) noexcept;

        // Real-time safe publish / read
        void publishTelemetry(int slotIndex, const TrackTelemetry& telemetry) noexcept;
        bool readCommand(int slotIndex, CorrectionCommand& outCommand) const noexcept;

        // Master Hub registration & control
        bool registerMasterHub(uint64_t hubInstanceId) noexcept;
        void unregisterMasterHub(uint64_t hubInstanceId) noexcept;
        bool isMasterHubActive() const noexcept;
        bool isDuplicateMasterHub(uint64_t hubInstanceId) const noexcept;
        void updateHubHeartbeat(uint64_t hubInstanceId) noexcept;

        // Purges stale/disconnected Track Nodes whose heartbeat expired
        void purgeStaleTrackSlots() noexcept;

        // Master Hub reads all active Track Nodes and dispatches commands
        int collectActiveTrackTelemetries(std::array<TrackTelemetry, kMaxTracks>& outTracks,
                                          std::array<int, kMaxTracks>& outSlotMap) const noexcept;
        void dispatchCommand(int slotIndex, const CorrectionCommand& cmd) noexcept;

        // Testing helper
        void resetAllForTests() noexcept;

    private:
        CommunicationManager() = default;

        std::atomic<uint64_t> nextInstanceId { 1 };
        std::array<TrackSlot, kMaxTracks> slots {};

        std::atomic<uint64_t> activeMasterHubId { 0 };
        std::atomic<uint64_t> masterHubHeartbeatMs { 0 };
    };
}
