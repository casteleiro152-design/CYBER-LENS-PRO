#include "MixLensEngine.h"

namespace MixLens
{
    MixLensEngine::MixLensEngine()
    {
        initializeUniqueId();
    }

    MixLensEngine::~MixLensEngine()
    {
        trackNode.deactivateRegistration();
        masterHub.deactivateHub();
    }

    void MixLensEngine::initializeUniqueId() noexcept
    {
        instanceId = CommunicationManager::getInstance().generateUniqueInstanceId();
        trackNode.setInstanceId(instanceId);
        masterHub.setInstanceId(instanceId);
        setMode(currentMode.load(std::memory_order_relaxed));
    }

    void MixLensEngine::setMode(PluginMode newMode) noexcept
    {
        currentMode.store(newMode, std::memory_order_release);
        if (newMode == PluginMode::TrackNode)
        {
            masterHub.deactivateHub();
            trackNode.activateRegistration();
        }
        else
        {
            trackNode.deactivateRegistration();
            masterHub.activateHub();
        }
    }

    void MixLensEngine::prepare(double sampleRate, int maxBlockSize, int numChannels)
    {
        trackNode.prepare(sampleRate, maxBlockSize, numChannels);
    }

    void MixLensEngine::reset() noexcept
    {
        trackNode.reset();
    }

    void MixLensEngine::processAudio(juce::AudioBuffer<float>& buffer, const TrackNodeParams& trackParams) noexcept
    {
        if (currentMode.load(std::memory_order_acquire) == PluginMode::TrackNode)
        {
            trackNode.processBlock(buffer, trackParams);
        }
        // In MasterHub mode, audio passes through untouched (transparent pass-through)
    }

    void MixLensEngine::updateHub(const MasterHubParams& hubParams)
    {
        if (currentMode.load(std::memory_order_acquire) == PluginMode::MasterHub)
        {
            masterHub.updateAnalysisAndDispatch(hubParams);
        }
    }
}
