#include "PluginProcessor.h"
#include "PluginEditor.h"

MixLensProAudioProcessor::MixLensProAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "MixLensProState", createParameterLayout())
{
    manualTrackName = {};
    engine.getTrackNode().setTrackName(getEffectiveTrackName());
    syncModeFromParameters();
    startTimerHz(30);
}

MixLensProAudioProcessor::~MixLensProAudioProcessor()
{
    stopTimer();
}

juce::AudioProcessorValueTreeState::ParameterLayout MixLensProAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("mode", 1), "Mode",
        juce::StringArray { "Track Node (Pista)", "Master Hub (Mezcla)" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("track_role", 1), "Track Role",
        juce::StringArray { "Instrumento", "Vocal", "Bass", "Kick", "Snare", "Guitar", "Keys (Teclados)", "Pads", "Drums", "Strings (Cuerdas)", "Winds (Vientos)" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("unmask_enabled", 1), "Unmask Enabled", true));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("bypass_correction", 1), "Bypass Correction", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("delta_solo", 1), "Delta Solo", false));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("unmask_mode", 1), "Unmask Mode",
        juce::StringArray { "EQ Dinamica", "Ducking", "EQ + Duck" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("priority_profile", 1), "Priority Profile",
        juce::StringArray { "Vocal Priority", "Bass Priority", "Kick Priority", "Snare Priority", "Custom Priority" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("amount_db", 1), "Amount",
        juce::NormalisableRange<float>(-12.0f, 0.0f, 0.1f), -3.5f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("sensitivity", 1), "Sensitivity",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 70.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("range_oct", 1), "Range",
        juce::NormalisableRange<float>(0.5f, 4.0f, 0.1f), 2.1f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("attack_ms", 1), "Attack",
        juce::NormalisableRange<float>(5.0f, 150.0f, 1.0f), 30.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("release_ms", 1), "Release",
        juce::NormalisableRange<float>(30.0f, 500.0f, 1.0f), 120.0f));

    return { params.begin(), params.end() };
}

void MixLensProAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    setLatencySamples(0);
}

void MixLensProAudioProcessor::releaseResources()
{
    engine.reset();
}

bool MixLensProAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;

    return true;
}

void MixLensProAudioProcessor::syncModeFromParameters()
{
    const int modeIdx = static_cast<int>(apvts.getRawParameterValue("mode")->load());
    const auto desiredMode = (modeIdx == 1) ? MixLens::PluginMode::MasterHub : MixLens::PluginMode::TrackNode;
    if (engine.getMode() != desiredMode)
        engine.setMode(desiredMode);
}

void MixLensProAudioProcessor::timerCallback()
{
    syncModeFromParameters();

    if (engine.getMode() == MixLens::PluginMode::MasterHub)
    {
        MixLens::MasterHubParams hp;
        hp.unmaskEnabled = apvts.getRawParameterValue("unmask_enabled")->load() > 0.5f;
        hp.unmaskMode = static_cast<MixLens::UnmaskMode>(static_cast<int>(apvts.getRawParameterValue("unmask_mode")->load()));
        hp.priorityProfile = static_cast<MixLens::PriorityProfile>(static_cast<int>(apvts.getRawParameterValue("priority_profile")->load()));
        hp.customPriorityTrackId = customPriorityTrackId.load(std::memory_order_relaxed);
        hp.amountDb = apvts.getRawParameterValue("amount_db")->load();
        hp.sensitivity = apvts.getRawParameterValue("sensitivity")->load() / 100.0f;
        hp.rangeOctaves = apvts.getRawParameterValue("range_oct")->load();
        hp.speedMs = apvts.getRawParameterValue("release_ms")->load();
        engine.updateHub(hp);
    }
}

void MixLensProAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    MixLens::TrackNodeParams tp;
    tp.unmaskLocal = apvts.getRawParameterValue("unmask_enabled")->load() > 0.5f;
    tp.bypassCorrection = apvts.getRawParameterValue("bypass_correction")->load() > 0.5f;
    tp.deltaSolo = apvts.getRawParameterValue("delta_solo")->load() > 0.5f;
    tp.amountDb = apvts.getRawParameterValue("amount_db")->load();
    tp.sensitivity = apvts.getRawParameterValue("sensitivity")->load() / 100.0f;
    tp.rangeOctaves = apvts.getRawParameterValue("range_oct")->load();
    tp.attackMs = apvts.getRawParameterValue("attack_ms")->load();
    tp.releaseMs = apvts.getRawParameterValue("release_ms")->load();
    tp.role = static_cast<MixLens::TrackRole>(static_cast<int>(apvts.getRawParameterValue("track_role")->load()));

    engine.processAudio(buffer, tp);
}

void MixLensProAudioProcessor::updateTrackProperties(const TrackProperties& properties)
{
    if (properties.name.isNotEmpty())
    {
        hostTrackName = properties.name;
        engine.getTrackNode().setTrackName(getEffectiveTrackName());
    }
}

void MixLensProAudioProcessor::setManualTrackName(const juce::String& name)
{
    manualTrackName = name.trim();
    engine.getTrackNode().setTrackName(getEffectiveTrackName());
}

juce::String MixLensProAudioProcessor::getEffectiveTrackName() const
{
    if (manualTrackName.isNotEmpty())
        return manualTrackName;
    if (hostTrackName.isNotEmpty())
        return hostTrackName;
    return "Track " + juce::String(engine.getInstanceId());
}

void MixLensProAudioProcessor::applyEQSuggestions()
{
    if (auto* p = apvts.getParameter("unmask_enabled"))
        p->setValueNotifyingHost(1.0f);
    if (auto* p = apvts.getParameter("unmask_mode"))
        p->setValueNotifyingHost(0.0f); // Dynamic EQ
}

void MixLensProAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("manualTrackName", manualTrackName, nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void MixLensProAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml(*xmlState);
        if (tree.hasProperty("manualTrackName"))
        {
            manualTrackName = tree.getProperty("manualTrackName").toString();
            engine.getTrackNode().setTrackName(getEffectiveTrackName());
        }
        apvts.replaceState(tree);
        // Keep existing unique instance ID (avoids ghost/accumulating track numbers)
        syncModeFromParameters();
    }
}

juce::AudioProcessorEditor* MixLensProAudioProcessor::createEditor()
{
    return new MixLensProAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MixLensProAudioProcessor();
}
