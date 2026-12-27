#include "TrackNode.h"

namespace MixLens
{
    TrackNode::TrackNode()
    {
        std::strncpy(trackNameBuf, "Track", sizeof(trackNameBuf) - 1);
    }

    TrackNode::~TrackNode()
    {
        deactivateRegistration();
    }

    void TrackNode::setInstanceId(uint64_t newId) noexcept
    {
        if (instanceId == newId)
            return;
        const bool wasReg = (slotIndex >= 0);
        deactivateRegistration();
        instanceId = newId;
        if (wasReg)
            activateRegistration();
    }

    void TrackNode::setTrackName(const juce::String& name)
    {
        std::memset(trackNameBuf, 0, sizeof(trackNameBuf));
        auto utf8 = name.isNotEmpty() ? name.toRawUTF8() : "Track";
        std::strncpy(trackNameBuf, utf8, sizeof(trackNameBuf) - 1);
    }

    juce::String TrackNode::getTrackName() const
    {
        return juce::String::fromUTF8(trackNameBuf);
    }

    void TrackNode::activateRegistration() noexcept
    {
        if (slotIndex < 0 && instanceId != 0)
            slotIndex = CommunicationManager::getInstance().registerTrackNode(instanceId);
    }

    void TrackNode::deactivateRegistration() noexcept
    {
        if (slotIndex >= 0)
        {
            CommunicationManager::getInstance().unregisterTrackNode(slotIndex, instanceId);
            slotIndex = -1;
        }
        connectedToHub.store(false, std::memory_order_relaxed);
    }

    void TrackNode::prepare(double sampleRate, int maxBlockSize, int numChannels)
    {
        analyzer.prepare(sampleRate);
        dynamicEQ.prepare(sampleRate, maxBlockSize, numChannels);
    }

    void TrackNode::reset() noexcept
    {
        analyzer.reset();
        dynamicEQ.reset();
    }

    void TrackNode::processBlock(juce::AudioBuffer<float>& buffer, const TrackNodeParams& params) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const float* left = buffer.getNumChannels() > 0 ? buffer.getReadPointer(0) : nullptr;
        const float* right = buffer.getNumChannels() > 1 ? buffer.getReadPointer(1) : left;

        // 1. Analyze incoming pre-correction signal
        analyzer.pushBlock(left, right, numSamples);

        // 2. Read correction command from Master Hub (lock-free)
        auto& comm = CommunicationManager::getInstance();
        CorrectionCommand cmd {};
        const bool hubOnline = comm.readCommand(slotIndex, cmd);
        connectedToHub.store(hubOnline, std::memory_order_relaxed);

        if (hubOnline)
        {
            // Combine hub command with local limits
            cmd.globalAmountDb = std::max(cmd.globalAmountDb, params.amountDb);
            cmd.attackMs = params.attackMs;
            cmd.releaseMs = params.releaseMs;
            lastCommandMode.store(cmd.mode, std::memory_order_relaxed);
        }
        else
        {
            cmd.enabled = false;
        }

        // 3. Apply real-time dynamic EQ / ducking
        const bool effectiveBypass = params.bypassCorrection || !params.unmaskLocal || params.excluded || !hubOnline;
        dynamicEQ.process(buffer, cmd, effectiveBypass, params.deltaSolo);

        // 4. Publish telemetry to Master Hub
        if (slotIndex >= 0)
        {
            TrackTelemetry tel {};
            tel.instanceId = instanceId;
            std::memcpy(tel.trackName, trackNameBuf, sizeof(tel.trackName));
            tel.role = params.role;
            tel.active = true;
            tel.bypassed = params.bypassCorrection;
            tel.excluded = params.excluded;
            tel.rmsDb = analyzer.getRmsDb();
            tel.peakDb = analyzer.getPeakDb();
            tel.phaseCorrelation = analyzer.getPhaseCorrelation();
            tel.activeReductionDb = dynamicEQ.getCurrentReductionDb();
            tel.primaryFreqHz = analyzer.getDominantFreqHz();
            tel.spectrumDb = analyzer.getSmoothedBandsDb();
            tel.lastHeartbeatMs = static_cast<uint64_t>(juce::Time::getMillisecondCounter());
            comm.publishTelemetry(slotIndex, tel);
        }
    }
}
