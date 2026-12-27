#pragma once

#include "PluginProcessor.h"
#include "LookAndFeel.h"

class MixLensProAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit MixLensProAudioProcessorEditor(MixLensProAudioProcessor&);
    ~MixLensProAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateModeVisibility();

    void paintHeader(juce::Graphics& g, juce::Rectangle<int> area);
    void paintTrackNodeView(juce::Graphics& g, juce::Rectangle<int> area);
    void paintMasterHubView(juce::Graphics& g, juce::Rectangle<int> area);

    void drawSpectrumGrid(juce::Graphics& g, juce::Rectangle<int> area);
    void drawSpectrumCurve(juce::Graphics& g, juce::Rectangle<int> area,
                           const std::array<float, MixLens::kNumBands>& bandsDb,
                           juce::Colour strokeCol, juce::Colour fillCol);
    void drawHistorySpectrogram(juce::Graphics& g, juce::Rectangle<int> area);
    void drawHeatmapView(juce::Graphics& g, juce::Rectangle<int> area);
    void drawPhaseView(juce::Graphics& g, juce::Rectangle<int> area);

    MixLensProAudioProcessor& audioProcessor;
    MixLens::MixLensLookAndFeel lnf;

    // Header
    juce::ComboBox modeSelector;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;

    // Track Node Controls
    juce::TextEditor trackNameEditor;
    juce::ComboBox roleSelector;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> roleAttachment;

    juce::TextButton tnTabSpectrum { "Espectro" };
    juce::TextButton tnTabHistory  { "Historial" };
    bool tnShowHistory = false;

    juce::ToggleButton unmaskToggle { "Unmask" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> unmaskAttachment;

    juce::TextButton deltaButton { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAttachment;

    juce::TextButton bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    // Shared Rotary Knobs (Amount, Sensitivity, Range, Attack, Release/Speed)
    juce::Slider amountSlider, sensitivitySlider, rangeSlider, attackSlider, releaseSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAtt, sensAtt, rangeAtt, attackAtt, releaseAtt;

    // Master Hub Controls
    juce::TextButton hubTabSpectrum  { "Espectro" };
    juce::TextButton hubTabConflicts { "Conflictos" };
    juce::TextButton hubTabHeatmap   { "Heatmap" };
    juce::TextButton hubTabPhase     { "Fase" };
    int hubActiveTab = 0;

    juce::ComboBox priorityProfileBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> priorityAttachment;

    juce::ComboBox unmaskModeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> unmaskModeAttachment;

    juce::TextButton applySuggestionsBtn { "Aplicar Sugerencias" };

    // Local Track Node spectrum history ring buffer
    std::array<std::array<float, MixLens::kNumBands>, MixLens::kHistoryFrames> historyBuffer {};
    int historyWriteRow = 0;

    MixLens::PluginMode lastRenderedMode = MixLens::PluginMode::TrackNode;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixLensProAudioProcessorEditor)
};
