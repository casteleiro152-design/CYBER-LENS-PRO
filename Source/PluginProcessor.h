#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "MixLensEngine.h"

class MixLensProAudioProcessor : public juce::AudioProcessor,
                                 private juce::Timer
{
public:
    MixLensProAudioProcessor();
    ~MixLensProAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;
    void updateTrackProperties(const TrackProperties& properties) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    MixLens::MixLensEngine& getEngine() noexcept { return engine; }

    void setManualTrackName(const juce::String& name);
    juce::String getEffectiveTrackName() const;

    void setCustomPriorityTrackId(uint64_t trackId) noexcept { customPriorityTrackId.store(trackId, std::memory_order_relaxed); }
    uint64_t getCustomPriorityTrackId() const noexcept { return customPriorityTrackId.load(std::memory_order_relaxed); }

    void applyEQSuggestions();

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void timerCallback() override;
    void syncModeFromParameters();

    juce::AudioProcessorValueTreeState apvts;
    MixLens::MixLensEngine engine;

    juce::String hostTrackName;
    juce::String manualTrackName;
    std::atomic<uint64_t> customPriorityTrackId { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixLensProAudioProcessor)
};
