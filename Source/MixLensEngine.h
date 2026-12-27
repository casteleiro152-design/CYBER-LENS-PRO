#pragma once

#include "MixLensCommon.h"
#include "TrackNode.h"
#include "MasterHub.h"

namespace MixLens
{
    class MixLensEngine
    {
    public:
        MixLensEngine();
        ~MixLensEngine();

        void initializeUniqueId() noexcept;
        uint64_t getInstanceId() const noexcept { return instanceId; }

        void setMode(PluginMode newMode) noexcept;
        PluginMode getMode() const noexcept { return currentMode.load(std::memory_order_acquire); }

        void prepare(double sampleRate, int maxBlockSize, int numChannels);
        void reset() noexcept;

        // Audio thread
        void processAudio(juce::AudioBuffer<float>& buffer, const TrackNodeParams& trackParams) noexcept;

        // Message/Timer thread
        void updateHub(const MasterHubParams& hubParams);

        TrackNode& getTrackNode() noexcept { return trackNode; }
        const TrackNode& getTrackNode() const noexcept { return trackNode; }

        MasterHub& getMasterHub() noexcept { return masterHub; }
        const MasterHub& getMasterHub() const noexcept { return masterHub; }

    private:
        uint64_t instanceId = 0;
        std::atomic<PluginMode> currentMode { PluginMode::TrackNode };
        TrackNode trackNode;
        MasterHub masterHub;
    };
}
