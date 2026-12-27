#pragma once

#include "MixLensCommon.h"
#include "SpectrumAnalyzer.h"
#include "DynamicEQ.h"
#include "CommunicationManager.h"

namespace MixLens
{
    struct TrackNodeParams
    {
        bool unmaskLocal = true;
        bool bypassCorrection = false;
        bool deltaSolo = false;
        bool excluded = false;
        float amountDb = -3.5f;
        float sensitivity = 0.7f;
        float rangeOctaves = 2.1f;
        float attackMs = 30.0f;
        float releaseMs = 120.0f;
        TrackRole role = TrackRole::Instrument;
    };

    class TrackNode
    {
    public:
        TrackNode();
        ~TrackNode();

        void setInstanceId(uint64_t newId) noexcept;
        uint64_t getInstanceId() const noexcept { return instanceId; }

        void setTrackName(const juce::String& name);
        juce::String getTrackName() const;

        void activateRegistration() noexcept;
        void deactivateRegistration() noexcept;

        void prepare(double sampleRate, int maxBlockSize, int numChannels);
        void reset() noexcept;

        void processBlock(juce::AudioBuffer<float>& buffer, const TrackNodeParams& params) noexcept;

        bool isConnectedToHub() const noexcept { return connectedToHub.load(std::memory_order_relaxed); }
        float getActiveReductionDb() const noexcept { return dynamicEQ.getCurrentReductionDb(); }
        float getActiveFreqHz() const noexcept { return dynamicEQ.getPrimaryActiveFreqHz(); }
        float getActiveQ() const noexcept { return dynamicEQ.getPrimaryActiveQ(); }
        UnmaskMode getActiveMode() const noexcept { return lastCommandMode.load(std::memory_order_relaxed); }

        const std::array<float, kNumBands>& getSpectrumDb() const noexcept { return analyzer.getSmoothedBandsDb(); }
        float getPhaseCorrelation() const noexcept { return analyzer.getPhaseCorrelation(); }

    private:
        uint64_t instanceId = 0;
        int slotIndex = -1;
        char trackNameBuf[64] = { 0 };

        SpectrumAnalyzer analyzer;
        DynamicEQ dynamicEQ;

        std::atomic<bool> connectedToHub { false };
        std::atomic<UnmaskMode> lastCommandMode { UnmaskMode::DynamicEQ };
    };
}
