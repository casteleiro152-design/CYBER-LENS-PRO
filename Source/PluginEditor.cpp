#include "PluginEditor.h"

namespace
{
    void configureKnob(juce::Slider& s, const juce::String& suffix)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
        s.setTextValueSuffix(suffix);
        s.setColour(juce::Slider::textBoxTextColourId, MixLens::Palette::textPrimary);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    juce::Colour trackColorForIndex(int idx)
    {
        static const juce::Colour cols[] = {
            MixLens::Palette::neonViolet,
            MixLens::Palette::statusGreen,
            MixLens::Palette::alertYellow,
            MixLens::Palette::electricBlue,
            MixLens::Palette::neonCyan,
            juce::Colour(0xFFFF6EC7),
            juce::Colour(0xFFFF8A3D),
            juce::Colour(0xFF7CFFB2)
        };
        return cols[static_cast<size_t>(idx) % 8];
    }

    juce::String formatFreq(float hz)
    {
        if (hz >= 1000.0f)
            return juce::String(hz / 1000.0f, 1) + " kHz";
        return juce::String(static_cast<int>(std::round(hz))) + " Hz";
    }
}

MixLensProAudioProcessorEditor::MixLensProAudioProcessorEditor(MixLensProAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&lnf);
    setSize(980, 620);

    for (auto& row : historyBuffer)
        row.fill(MixLens::kMinDb);

    // Header mode selector
    modeSelector.addItem("Track Node (Pista)", 1);
    modeSelector.addItem("Master Hub (Mezcla)", 2);
    addAndMakeVisible(modeSelector);
    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.getAPVTS(), "mode", modeSelector);

    // Track Node controls
    trackNameEditor.setText(audioProcessor.getEffectiveTrackName(), false);
    trackNameEditor.onReturnKey = [this] { if (trackNameEditor.getText() != audioProcessor.getEffectiveTrackName()) audioProcessor.setManualTrackName(trackNameEditor.getText()); };
    trackNameEditor.onFocusLost = [this] { if (trackNameEditor.getText() != audioProcessor.getEffectiveTrackName()) audioProcessor.setManualTrackName(trackNameEditor.getText()); };
    addAndMakeVisible(trackNameEditor);

    roleSelector.addItemList({ "Instrumento", "Vocal", "Bass", "Kick", "Snare", "Guitar", "Keys (Teclados)", "Pads", "Drums", "Strings (Cuerdas)", "Winds (Vientos)" }, 1);
    addAndMakeVisible(roleSelector);
    roleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.getAPVTS(), "track_role", roleSelector);

    tnTabSpectrum.setClickingTogglesState(false);
    tnTabHistory.setClickingTogglesState(false);
    tnTabSpectrum.setToggleState(true, juce::dontSendNotification);
    tnTabSpectrum.onClick = [this] { tnShowHistory = false; tnTabSpectrum.setToggleState(true, juce::dontSendNotification); tnTabHistory.setToggleState(false, juce::dontSendNotification); repaint(); };
    tnTabHistory.onClick  = [this] { tnShowHistory = true;  tnTabSpectrum.setToggleState(false, juce::dontSendNotification); tnTabHistory.setToggleState(true, juce::dontSendNotification); repaint(); };
    addAndMakeVisible(tnTabSpectrum);
    addAndMakeVisible(tnTabHistory);

    addAndMakeVisible(unmaskToggle);
    unmaskAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.getAPVTS(), "unmask_enabled", unmaskToggle);

    deltaButton.setClickingTogglesState(true);
    deltaButton.setColour(juce::TextButton::buttonOnColourId, MixLens::Palette::alertRed.withAlpha(0.85f));
    addAndMakeVisible(deltaButton);
    deltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.getAPVTS(), "delta_solo", deltaButton);

    bypassButton.setClickingTogglesState(true);
    addAndMakeVisible(bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.getAPVTS(), "bypass_correction", bypassButton);

    // Rotary knobs
    configureKnob(amountSlider, " dB");
    configureKnob(sensitivitySlider, " %");
    configureKnob(rangeSlider, " oct");
    configureKnob(attackSlider, " ms");
    configureKnob(releaseSlider, " ms");

    for (auto* s : { &amountSlider, &sensitivitySlider, &rangeSlider, &attackSlider, &releaseSlider })
        addAndMakeVisible(*s);

    amountAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.getAPVTS(), "amount_db", amountSlider);
    sensAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.getAPVTS(), "sensitivity", sensitivitySlider);
    rangeAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.getAPVTS(), "range_oct", rangeSlider);
    attackAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.getAPVTS(), "attack_ms", attackSlider);
    releaseAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.getAPVTS(), "release_ms", releaseSlider);

    // Master Hub tabs
    auto setHubTab = [this](int idx)
    {
        hubActiveTab = idx;
        hubTabSpectrum.setToggleState(idx == 0, juce::dontSendNotification);
        hubTabConflicts.setToggleState(idx == 1, juce::dontSendNotification);
        hubTabHeatmap.setToggleState(idx == 2, juce::dontSendNotification);
        hubTabPhase.setToggleState(idx == 3, juce::dontSendNotification);
        repaint();
    };
    hubTabSpectrum.onClick  = [setHubTab] { setHubTab(0); };
    hubTabConflicts.onClick = [setHubTab] { setHubTab(1); };
    hubTabHeatmap.onClick   = [setHubTab] { setHubTab(2); };
    hubTabPhase.onClick     = [setHubTab] { setHubTab(3); };
    setHubTab(0);

    for (auto* b : { &hubTabSpectrum, &hubTabConflicts, &hubTabHeatmap, &hubTabPhase })
        addAndMakeVisible(*b);

    priorityProfileBox.addItemList({ "Vocal Priority", "Bass Priority", "Kick Priority", "Snare Priority", "Custom Priority" }, 1);
    addAndMakeVisible(priorityProfileBox);
    priorityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.getAPVTS(), "priority_profile", priorityProfileBox);

    unmaskModeBox.addItemList({ "EQ Dinamica", "Ducking", "EQ + Duck" }, 1);
    addAndMakeVisible(unmaskModeBox);
    unmaskModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.getAPVTS(), "unmask_mode", unmaskModeBox);

    applySuggestionsBtn.onClick = [this] { audioProcessor.applyEQSuggestions(); };
    addAndMakeVisible(applySuggestionsBtn);

    updateModeVisibility();
    startTimerHz(30);
}

MixLensProAudioProcessorEditor::~MixLensProAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void MixLensProAudioProcessorEditor::updateModeVisibility()
{
    const auto mode = audioProcessor.getEngine().getMode();
    const bool isTrack = (mode == MixLens::PluginMode::TrackNode);
    const bool isHub = !isTrack;

    trackNameEditor.setVisible(isTrack);
    roleSelector.setVisible(isTrack);
    tnTabSpectrum.setVisible(isTrack);
    tnTabHistory.setVisible(isTrack);
    deltaButton.setVisible(isTrack);
    bypassButton.setVisible(isTrack);
    attackSlider.setVisible(isTrack);

    hubTabSpectrum.setVisible(isHub);
    hubTabConflicts.setVisible(isHub);
    hubTabHeatmap.setVisible(isHub);
    hubTabPhase.setVisible(isHub);
    priorityProfileBox.setVisible(isHub);
    unmaskModeBox.setVisible(isHub);
    applySuggestionsBtn.setVisible(isHub);

    unmaskToggle.setButtonText(isTrack ? "Unmask (Local)" : "Unmask (Dinamico)");

    lastRenderedMode = mode;
    resized();
    repaint();
}

void MixLensProAudioProcessorEditor::timerCallback()
{
    const auto mode = audioProcessor.getEngine().getMode();
    if (mode != lastRenderedMode)
        updateModeVisibility();

    if (mode == MixLens::PluginMode::TrackNode)
    {
        historyBuffer[static_cast<size_t>(historyWriteRow)] = audioProcessor.getEngine().getTrackNode().getSpectrumDb();
        historyWriteRow = (historyWriteRow + 1) % MixLens::kHistoryFrames;
        if (!trackNameEditor.hasKeyboardFocus(true))
        {
            const auto effName = audioProcessor.getEffectiveTrackName();
            if (trackNameEditor.getText() != effName)
                trackNameEditor.setText(effName, false);
        }
    }

    repaint();
}

void MixLensProAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(12);
    auto header = area.removeFromTop(52);
    modeSelector.setBounds(header.getCentreX() - 105, header.getY() + 10, 210, 30);

    area.removeFromTop(8);

    if (audioProcessor.getEngine().getMode() == MixLens::PluginMode::TrackNode)
    {
        auto bottomBar = area.removeFromBottom(124);
        area.removeFromBottom(10);

        auto leftCol = area.removeFromLeft(210);
        area.removeFromLeft(10);
        auto rightCol = area.removeFromRight(230);
        area.removeFromRight(10);

        // Left column: Track Name & Role
        trackNameEditor.setBounds(leftCol.getX() + 12, leftCol.getY() + 36, leftCol.getWidth() - 24, 28);
        roleSelector.setBounds(leftCol.getX() + 12, leftCol.getY() + 104, leftCol.getWidth() - 24, 28);

        // Center top tabs
        tnTabSpectrum.setBounds(area.getRight() - 178, area.getY() + 10, 80, 24);
        tnTabHistory.setBounds(area.getRight() - 92, area.getY() + 10, 80, 24);

        // Bottom controls bar
        unmaskToggle.setBounds(bottomBar.getX() + 14, bottomBar.getCentreY() - 14, 155, 28);
        deltaButton.setBounds(bottomBar.getRight() - 165, bottomBar.getCentreY() - 34, 150, 28);
        bypassButton.setBounds(bottomBar.getRight() - 165, bottomBar.getCentreY() + 2, 150, 28);

        auto knobArea = bottomBar.withTrimmedLeft(185).withTrimmedRight(180);
        const int kw = knobArea.getWidth() / 5;
        amountSlider.setBounds(knobArea.removeFromLeft(kw).reduced(4, 16));
        sensitivitySlider.setBounds(knobArea.removeFromLeft(kw).reduced(4, 16));
        rangeSlider.setBounds(knobArea.removeFromLeft(kw).reduced(4, 16));
        attackSlider.setBounds(knobArea.removeFromLeft(kw).reduced(4, 16));
        releaseSlider.setBounds(knobArea.reduced(4, 16));
    }
    else
    {
        // Master Hub layout
        auto statusBar = area.removeFromBottom(28);
        juce::ignoreUnused(statusBar);
        area.removeFromBottom(8);

        auto leftSidebar = area.removeFromLeft(185);
        juce::ignoreUnused(leftSidebar);
        area.removeFromLeft(10);

        auto rightPanel = area.removeFromRight(250);
        area.removeFromRight(10);

        auto bottomControls = area.removeFromBottom(165);
        area.removeFromBottom(10);

        // Top tabs in center analyzer
        int tx = area.getX() + 10;
        const int ty = area.getY() + 10;
        hubTabSpectrum.setBounds(tx, ty, 82, 24);  tx += 88;
        hubTabConflicts.setBounds(tx, ty, 82, 24); tx += 88;
        hubTabHeatmap.setBounds(tx, ty, 82, 24);   tx += 88;
        hubTabPhase.setBounds(tx, ty, 70, 24);

        // Bottom Unmask panel
        auto leftUnmask = bottomControls.removeFromLeft(190).reduced(10, 8);
        unmaskToggle.setBounds(leftUnmask.removeFromTop(26));
        leftUnmask.removeFromTop(18);
        priorityProfileBox.setBounds(leftUnmask.removeFromTop(28));
        leftUnmask.removeFromTop(16);
        unmaskModeBox.setBounds(leftUnmask.removeFromTop(28));

        auto knobArea = bottomControls.reduced(6, 18);
        const int kw = knobArea.getWidth() / 4;
        amountSlider.setBounds(knobArea.removeFromLeft(kw).reduced(4, 4));
        sensitivitySlider.setBounds(knobArea.removeFromLeft(kw).reduced(4, 4));
        rangeSlider.setBounds(knobArea.removeFromLeft(kw).reduced(4, 4));
        releaseSlider.setBounds(knobArea.reduced(4, 4));

        // Right panel bottom: Apply Suggestions button
        applySuggestionsBtn.setBounds(rightPanel.getX() + 16, rightPanel.getBottom() - 42, rightPanel.getWidth() - 32, 30);
    }
}

void MixLensProAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(MixLens::Palette::bgDark);

    // Subtle neon outer frame
    g.setColour(MixLens::Palette::neonPurple.withAlpha(0.45f));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(4.0f), 10.0f, 1.5f);

    auto area = getLocalBounds().reduced(12);
    auto header = area.removeFromTop(52);
    paintHeader(g, header);

    area.removeFromTop(8);
    if (audioProcessor.getEngine().getMode() == MixLens::PluginMode::TrackNode)
        paintTrackNodeView(g, area);
    else
        paintMasterHubView(g, area);
}

void MixLensProAudioProcessorEditor::paintHeader(juce::Graphics& g, juce::Rectangle<int> area)
{
    MixLens::MixLensLookAndFeel::drawPanel(g, area, MixLens::Palette::neonPurple.withAlpha(0.55f), 8.0f);

    // Brand logo bars
    const int bx = area.getX() + 16;
    const int by = area.getCentreY();
    const int heights[5] = { 10, 18, 26, 16, 12 };
    for (int i = 0; i < 5; ++i)
    {
        g.setColour((i % 2 == 0) ? MixLens::Palette::neonViolet : MixLens::Palette::neonCyan);
        g.fillRoundedRectangle(static_cast<float>(bx + i * 6), static_cast<float>(by - heights[i] / 2), 4.0f, static_cast<float>(heights[i]), 2.0f);
    }

    g.setColour(MixLens::Palette::textPrimary);
    g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
    g.drawText("CyberLens Pro", area.getX() + 54, area.getY() + 6, 200, 24, juce::Justification::centredLeft);

    g.setColour(MixLens::Palette::neonCyan.withAlpha(0.85f));
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.drawText("Analyzer & Unmasker", area.getX() + 54, area.getY() + 28, 180, 16, juce::Justification::centredLeft);

    g.setColour(MixLens::Palette::textMuted);
    g.setFont(juce::Font(juce::FontOptions(12.5f)));
    g.drawText("Modo:", modeSelector.getX() - 48, modeSelector.getY(), 44, 30, juce::Justification::centredRight);

    // Connection / Hub badge on right
    auto badgeArea = area.removeFromRight(175).reduced(10, 12);
    const bool isTrack = (audioProcessor.getEngine().getMode() == MixLens::PluginMode::TrackNode);
    bool ok = isTrack ? audioProcessor.getEngine().getTrackNode().isConnectedToHub()
                      : !audioProcessor.getEngine().getMasterHub().isDuplicateHub();

    g.setColour(ok ? MixLens::Palette::statusGreen : MixLens::Palette::alertRed);
    g.fillEllipse(static_cast<float>(badgeArea.getX()), static_cast<float>(badgeArea.getCentreY() - 4), 8.0f, 8.0f);
    g.setColour(MixLens::Palette::textPrimary);
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    const juce::String statusText = isTrack
        ? (ok ? "Hub Conectado" : "Sin Master Hub")
        : (ok ? "Master Hub Activo" : "Hub Duplicado!");
    g.drawText(statusText, badgeArea.withTrimmedLeft(14), juce::Justification::centredLeft);
}

void MixLensProAudioProcessorEditor::paintTrackNodeView(juce::Graphics& g, juce::Rectangle<int> area)
{
    auto bottomBar = area.removeFromBottom(124);
    area.removeFromBottom(10);

    auto leftCol = area.removeFromLeft(210);
    area.removeFromLeft(10);
    auto rightCol = area.removeFromRight(230);
    area.removeFromRight(10);

    // Left panel
    MixLens::MixLensLookAndFeel::drawPanel(g, leftCol);
    g.setColour(MixLens::Palette::textMuted);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("Pista Actual", leftCol.getX() + 12, leftCol.getY() + 12, 180, 18, juce::Justification::centredLeft);
    g.drawText("Rol de la Pista", leftCol.getX() + 12, leftCol.getY() + 80, 180, 18, juce::Justification::centredLeft);
    g.drawText("Comunicacion", leftCol.getX() + 12, leftCol.getY() + 152, 180, 18, juce::Justification::centredLeft);

    const bool connected = audioProcessor.getEngine().getTrackNode().isConnectedToHub();
    g.setColour(connected ? MixLens::Palette::statusGreen : MixLens::Palette::alertYellow);
    g.fillEllipse(static_cast<float>(leftCol.getX() + 14), static_cast<float>(leftCol.getY() + 180), 9.0f, 9.0f);
    g.setColour(MixLens::Palette::textPrimary);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText(connected ? "Conectado al Master Hub" : "Esperando Master Hub...",
               leftCol.getX() + 28, leftCol.getY() + 175, 175, 20, juce::Justification::centredLeft);

    // Center spectrum panel
    MixLens::MixLensLookAndFeel::drawPanel(g, area);
    g.setColour(MixLens::Palette::textPrimary);
    g.setFont(juce::Font(juce::FontOptions(13.5f, juce::Font::bold)));
    g.drawText("Analisis de Esta Pista", area.getX() + 12, area.getY() + 10, 220, 22, juce::Justification::centredLeft);

    auto plotArea = area.withTrimmedTop(42).reduced(12, 8);
    if (tnShowHistory)
        drawHistorySpectrogram(g, plotArea);
    else
    {
        drawSpectrumGrid(g, plotArea);
        drawSpectrumCurve(g, plotArea,
                          audioProcessor.getEngine().getTrackNode().getSpectrumDb(),
                          MixLens::Palette::neonViolet,
                          MixLens::Palette::neonPurple.withAlpha(0.28f));
    }

    // Right panel: Correction received
    MixLens::MixLensLookAndFeel::drawPanel(g, rightCol, MixLens::Palette::neonPurple.withAlpha(0.45f));
    g.setColour(MixLens::Palette::textPrimary);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText("Correccion Recibida", rightCol.getX() + 12, rightCol.getY() + 12, 200, 20, juce::Justification::centredLeft);
    g.setColour(MixLens::Palette::textMuted);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText("(desde Master Hub)", rightCol.getX() + 12, rightCol.getY() + 30, 200, 16, juce::Justification::centredLeft);

    auto& tn = audioProcessor.getEngine().getTrackNode();
    auto drawRow = [&](int y, const juce::String& label, const juce::String& val, juce::Colour valCol)
    {
        g.setColour(MixLens::Palette::textMuted);
        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.drawText(label, rightCol.getX() + 14, y, 120, 20, juce::Justification::centredLeft);
        g.setColour(valCol);
        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        g.drawText(val, rightCol.getX() + 120, y, rightCol.getWidth() - 134, 20, juce::Justification::centredRight);
    };

    drawRow(rightCol.getY() + 68,  "Reduccion Activa", juce::String(tn.getActiveReductionDb(), 1) + " dB", MixLens::Palette::neonViolet);
    drawRow(rightCol.getY() + 100, "Frecuencia",       formatFreq(tn.getActiveFreqHz()), MixLens::Palette::neonCyan);
    drawRow(rightCol.getY() + 132, "Ancho (Q)",        juce::String(tn.getActiveQ(), 1), MixLens::Palette::textPrimary);

    const char* modeStr = (tn.getActiveMode() == MixLens::UnmaskMode::Ducking) ? "Ducking"
                        : (tn.getActiveMode() == MixLens::UnmaskMode::EQPlusDuck) ? "EQ + Duck" : "EQ Dinamica";
    drawRow(rightCol.getY() + 164, "Modo", modeStr, MixLens::Palette::textPrimary);
    drawRow(rightCol.getY() + 196, "Fase (Corr)", juce::String(tn.getPhaseCorrelation(), 2),
            tn.getPhaseCorrelation() >= 0.0f ? MixLens::Palette::statusGreen : MixLens::Palette::alertRed);

    // Bottom knob bar
    MixLens::MixLensLookAndFeel::drawPanel(g, bottomBar);
    g.setColour(MixLens::Palette::textMuted);
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    const char* labels[5] = { "Amount", "Sensitivity", "Range", "Attack", "Release" };
    juce::Slider* sliders[5] = { &amountSlider, &sensitivitySlider, &rangeSlider, &attackSlider, &releaseSlider };
    for (int i = 0; i < 5; ++i)
        g.drawText(labels[i], sliders[i]->getX(), bottomBar.getY() + 4, sliders[i]->getWidth(), 16, juce::Justification::centred);
}

void MixLensProAudioProcessorEditor::paintMasterHubView(juce::Graphics& g, juce::Rectangle<int> area)
{
    auto& hub = audioProcessor.getEngine().getMasterHub();
    const auto& snap = hub.getSnapshot();
    const auto& tracks = hub.getTracks();
    const int trackCount = hub.getTrackCount();

    auto statusBar = area.removeFromBottom(28);
    area.removeFromBottom(8);

    auto leftSidebar = area.removeFromLeft(185);
    area.removeFromLeft(10);

    auto rightPanel = area.removeFromRight(250);
    area.removeFromRight(10);

    auto bottomControls = area.removeFromBottom(165);
    area.removeFromBottom(10);

    // Left sidebar: Connected Tracks
    MixLens::MixLensLookAndFeel::drawPanel(g, leftSidebar);
    g.setColour(MixLens::Palette::textPrimary);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText("Pistas (" + juce::String(trackCount) + ")", leftSidebar.getX() + 12, leftSidebar.getY() + 10, 160, 20, juce::Justification::centredLeft);

    for (int i = 0; i < std::min(trackCount, 12); ++i)
    {
        const int rowY = leftSidebar.getY() + 38 + i * 26;
        g.setColour(trackColorForIndex(i));
        g.fillEllipse(static_cast<float>(leftSidebar.getX() + 14), static_cast<float>(rowY + 6), 8.0f, 8.0f);
        g.setColour(MixLens::Palette::textPrimary);
        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.drawText(tracks[static_cast<size_t>(i)].getName(), leftSidebar.getX() + 28, rowY, 110, 20, juce::Justification::centredLeft);
        g.setColour(MixLens::Palette::textMuted);
        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText(juce::String(tracks[static_cast<size_t>(i)].activeReductionDb, 1) + "dB",
                   leftSidebar.getRight() - 48, rowY, 40, 20, juce::Justification::centredRight);
    }

    // Center panel: Analyzer / Conflicts / Heatmap / Phase
    MixLens::MixLensLookAndFeel::drawPanel(g, area);
    auto plotArea = area.withTrimmedTop(42).reduced(12, 8);

    if (hubActiveTab == 0 || hubActiveTab == 1)
    {
        drawSpectrumGrid(g, plotArea);
        for (int i = 0; i < std::min(trackCount, 8); ++i)
        {
            const auto col = trackColorForIndex(i);
            drawSpectrumCurve(g, plotArea, tracks[static_cast<size_t>(i)].spectrumDb, col, col.withAlpha(0.14f));
        }

        // Highlight top conflict zone in red
        if (snap.topConflicts[0].valid)
        {
            const auto& c0 = snap.topConflicts[0];
            const float x1 = plotArea.getX() + plotArea.getWidth() * (std::log(std::max(20.0f, c0.lowFreqHz) / 20.0f) / std::log(1000.0f));
            const float x2 = plotArea.getX() + plotArea.getWidth() * (std::log(std::max(20.0f, c0.highFreqHz) / 20.0f) / std::log(1000.0f));
            g.setColour(MixLens::Palette::alertRed.withAlpha(0.18f));
            g.fillRect(x1, static_cast<float>(plotArea.getY()), std::max(14.0f, x2 - x1), static_cast<float>(plotArea.getHeight()));
            g.setColour(MixLens::Palette::alertRed);
            g.drawRect(x1, static_cast<float>(plotArea.getY()), std::max(14.0f, x2 - x1), static_cast<float>(plotArea.getHeight()), 1.0f);
        }
    }
    else if (hubActiveTab == 2)
    {
        drawHeatmapView(g, plotArea);
    }
    else
    {
        drawPhaseView(g, plotArea);
    }

    // Bottom Unmask panel
    MixLens::MixLensLookAndFeel::drawPanel(g, bottomControls);
    g.setColour(MixLens::Palette::textMuted);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText("Pista Prioritaria", bottomControls.getX() + 10, bottomControls.getY() + 36, 160, 16, juce::Justification::centredLeft);
    g.drawText("Modo Unmask", bottomControls.getX() + 10, bottomControls.getY() + 82, 160, 16, juce::Justification::centredLeft);

    const char* hLabels[4] = { "Reduccion", "Sensibilidad", "Rango", "Velocidad" };
    juce::Slider* hSliders[4] = { &amountSlider, &sensitivitySlider, &rangeSlider, &releaseSlider };
    for (int i = 0; i < 4; ++i)
        g.drawText(hLabels[i], hSliders[i]->getX(), bottomControls.getY() + 6, hSliders[i]->getWidth(), 16, juce::Justification::centred);

    // Right panel: Top 5 Conflicts + EQ Guide
    auto topRight = rightPanel.removeFromTop(255);
    rightPanel.removeFromTop(10);
    MixLens::MixLensLookAndFeel::drawPanel(g, topRight);
    g.setColour(MixLens::Palette::textPrimary);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText("Conflictos (Top 5)", topRight.getX() + 12, topRight.getY() + 10, 220, 20, juce::Justification::centredLeft);

    for (int i = 0; i < MixLens::kMaxTopConflicts; ++i)
    {
        const auto& ci = snap.topConflicts[static_cast<size_t>(i)];
        const int y = topRight.getY() + 38 + i * 40;
        if (!ci.valid)
            continue;

        const auto sevCol = (ci.severity == MixLens::ConflictSeverity::High) ? MixLens::Palette::alertRed
                          : (ci.severity == MixLens::ConflictSeverity::Medium) ? MixLens::Palette::alertYellow
                          : MixLens::Palette::neonCyan;

        g.setColour(sevCol);
        g.fillRoundedRectangle(static_cast<float>(topRight.getX() + 12), static_cast<float>(y + 4), 4.0f, 28.0f, 2.0f);

        g.setColour(MixLens::Palette::textPrimary);
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        const juce::String title = juce::String::fromUTF8(ci.priorityName) + " vs. " + juce::String::fromUTF8(ci.competingName);
        g.drawText(title, topRight.getX() + 22, y, 160, 16, juce::Justification::centredLeft);

        g.setColour(MixLens::Palette::textMuted);
        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText(formatFreq(ci.lowFreqHz) + " - " + formatFreq(ci.highFreqHz), topRight.getX() + 22, y + 16, 160, 14, juce::Justification::centredLeft);

        g.setColour(sevCol);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(juce::String(static_cast<int>(std::round(ci.heuristicScorePct))) + " %",
                   topRight.getRight() - 54, y + 6, 42, 18, juce::Justification::centredRight);
    }

    // EQ Guide panel
    MixLens::MixLensLookAndFeel::drawPanel(g, rightPanel, MixLens::Palette::neonPurple.withAlpha(0.45f));
    g.setColour(MixLens::Palette::textPrimary);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText("Sugerencias de EQ", rightPanel.getX() + 12, rightPanel.getY() + 10, 220, 20, juce::Justification::centredLeft);

    for (int i = 0; i < 4; ++i)
    {
        const auto& sg = snap.suggestions[static_cast<size_t>(i)];
        if (!sg.valid)
            continue;
        const int y = rightPanel.getY() + 36 + i * 24;
        g.setColour(sg.isHighPass ? MixLens::Palette::neonCyan : MixLens::Palette::alertRed);
        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        const juce::String line = sg.isHighPass
            ? ("HPF @ " + formatFreq(sg.freqHz) + " (12 dB/oct)")
            : (juce::String(sg.gainDb, 1) + " dB @ " + formatFreq(sg.freqHz) + " (Q " + juce::String(sg.q, 1) + ")");
        g.drawText(line, rightPanel.getX() + 14, y, rightPanel.getWidth() - 28, 20, juce::Justification::centredLeft);
    }

    if (snap.hasSessionSummary)
    {
        g.setColour(MixLens::Palette::neonCyan);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawFittedText(juce::String::fromUTF8(snap.sessionSummary),
                         rightPanel.getX() + 12, rightPanel.getBottom() - 78,
                         rightPanel.getWidth() - 24, 30,
                         juce::Justification::centredLeft, 2);
    }

    // Bottom status bar (Mix Assistant)
    MixLens::MixLensLookAndFeel::drawPanel(g, statusBar);
    g.setColour(snap.duplicateHubDetected ? MixLens::Palette::alertRed : MixLens::Palette::textPrimary);
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    const juce::String mixStatus = snap.duplicateHubDetected
        ? "ADVERTENCIA: Multiples Master Hub detectados. Desactiva las instancias duplicadas."
        : ("Estado de la Mezcla: " + juce::String(snap.highConflicts) + " Altos, " + juce::String(snap.mediumConflicts) + " Medios");
    g.drawText(mixStatus, statusBar.getX() + 12, statusBar.getY(), 460, statusBar.getHeight(), juce::Justification::centredLeft);

    g.setColour(MixLens::Palette::neonViolet);
    g.drawText("Unmask General: " + juce::String(snap.totalUnmaskDb, 1) + " dB",
               statusBar.getCentreX() - 40, statusBar.getY(), 180, statusBar.getHeight(), juce::Justification::centred);

    g.setColour(MixLens::Palette::textMuted);
    g.drawText("Latencia: 0.0 ms", statusBar.getRight() - 120, statusBar.getY(), 108, statusBar.getHeight(), juce::Justification::centredRight);
}

void MixLensProAudioProcessorEditor::drawSpectrumGrid(juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour(MixLens::Palette::bgDark);
    g.fillRoundedRectangle(area.toFloat(), 6.0f);

    const float freqs[] = { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f };
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    for (float f : freqs)
    {
        const float norm = std::log(f / 20.0f) / std::log(1000.0f);
        const int x = area.getX() + static_cast<int>(norm * static_cast<float>(area.getWidth()));
        g.setColour(MixLens::Palette::borderMuted.withAlpha(0.4f));
        g.drawVerticalLine(x, static_cast<float>(area.getY()), static_cast<float>(area.getBottom() - 14));
        g.setColour(MixLens::Palette::textMuted);
        g.drawText(formatFreq(f), x - 20, area.getBottom() - 14, 40, 14, juce::Justification::centred);
    }

    for (int db = 0; db >= -60; db -= 12)
    {
        const float norm = static_cast<float>(db - MixLens::kMinDb) / (MixLens::kMaxDb - MixLens::kMinDb);
        const int y = area.getBottom() - 16 - static_cast<int>(norm * static_cast<float>(area.getHeight() - 20));
        g.setColour(MixLens::Palette::borderMuted.withAlpha(0.35f));
        g.drawHorizontalLine(y, static_cast<float>(area.getX()), static_cast<float>(area.getRight()));
    }
}

void MixLensProAudioProcessorEditor::drawSpectrumCurve(juce::Graphics& g, juce::Rectangle<int> area,
                                                       const std::array<float, MixLens::kNumBands>& bandsDb,
                                                       juce::Colour strokeCol, juce::Colour fillCol)
{
    juce::Path p;
    const float w = static_cast<float>(area.getWidth());
    const float h = static_cast<float>(area.getHeight() - 18);
    const float bottomY = static_cast<float>(area.getBottom() - 16);

    for (int b = 0; b < MixLens::kNumBands; ++b)
    {
        const float x = static_cast<float>(area.getX()) + (static_cast<float>(b) / static_cast<float>(MixLens::kNumBands - 1)) * w;
        const float norm = std::clamp((bandsDb[static_cast<size_t>(b)] - MixLens::kMinDb) / (MixLens::kMaxDb - MixLens::kMinDb), 0.0f, 1.0f);
        const float y = bottomY - norm * h;
        if (b == 0) p.startNewSubPath(x, y);
        else p.lineTo(x, y);
    }

    juce::Path fillPath(p);
    fillPath.lineTo(static_cast<float>(area.getRight()), bottomY);
    fillPath.lineTo(static_cast<float>(area.getX()), bottomY);
    fillPath.closeSubPath();

    g.setColour(fillCol);
    g.fillPath(fillPath);
    g.setColour(strokeCol);
    g.strokePath(p, juce::PathStrokeType(1.6f));
}

void MixLensProAudioProcessorEditor::drawHistorySpectrogram(juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour(MixLens::Palette::bgDark);
    g.fillRoundedRectangle(area.toFloat(), 6.0f);

    const float cellW = static_cast<float>(area.getWidth()) / static_cast<float>(MixLens::kNumBands);
    const float cellH = static_cast<float>(area.getHeight()) / static_cast<float>(MixLens::kHistoryFrames);

    for (int row = 0; row < MixLens::kHistoryFrames; ++row)
    {
        const int idx = (historyWriteRow + row) % MixLens::kHistoryFrames;
        const float y = static_cast<float>(area.getY()) + static_cast<float>(row) * cellH;
        for (int b = 0; b < MixLens::kNumBands; b += 2)
        {
            const float norm = std::clamp((historyBuffer[static_cast<size_t>(idx)][static_cast<size_t>(b)] - MixLens::kMinDb) / 72.0f, 0.0f, 1.0f);
            if (norm > 0.08f)
            {
                g.setColour(MixLens::Palette::neonPurple.interpolatedWith(MixLens::Palette::neonCyan, norm).withAlpha(norm));
                g.fillRect(static_cast<float>(area.getX()) + static_cast<float>(b) * cellW, y, cellW * 2.0f, cellH + 0.5f);
            }
        }
    }
}

void MixLensProAudioProcessorEditor::drawHeatmapView(juce::Graphics& g, juce::Rectangle<int> area)
{
    drawSpectrumGrid(g, area);
    const auto& heat = audioProcessor.getEngine().getMasterHub().getSnapshot().conflictHeatmap;
    const float cellW = static_cast<float>(area.getWidth()) / static_cast<float>(MixLens::kNumBands);
    for (int b = 0; b < MixLens::kNumBands; ++b)
    {
        const float v = std::clamp(heat[static_cast<size_t>(b)], 0.0f, 1.0f);
        if (v > 0.05f)
        {
            const auto col = MixLens::Palette::alertYellow.interpolatedWith(MixLens::Palette::alertRed, v).withAlpha(v * 0.8f);
            g.setColour(col);
            const float barH = v * static_cast<float>(area.getHeight() - 20);
            g.fillRect(static_cast<float>(area.getX()) + static_cast<float>(b) * cellW,
                       static_cast<float>(area.getBottom() - 16) - barH,
                       cellW + 0.5f, barH);
        }
    }
}

void MixLensProAudioProcessorEditor::drawPhaseView(juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour(MixLens::Palette::bgDark);
    g.fillRoundedRectangle(area.toFloat(), 6.0f);

    const auto& tracks = audioProcessor.getEngine().getMasterHub().getTracks();
    const int count = std::min(audioProcessor.getEngine().getMasterHub().getTrackCount(), 8);

    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    for (int i = 0; i < count; ++i)
    {
        const int y = area.getY() + 14 + i * 26;
        const float corr = tracks[static_cast<size_t>(i)].phaseCorrelation;
        g.setColour(MixLens::Palette::textPrimary);
        g.drawText(tracks[static_cast<size_t>(i)].getName(), area.getX() + 10, y, 100, 20, juce::Justification::centredLeft);

        auto meter = juce::Rectangle<int>(area.getX() + 115, y + 5, area.getWidth() - 175, 10);
        g.setColour(MixLens::Palette::borderMuted);
        g.fillRoundedRectangle(meter.toFloat(), 4.0f);

        const float norm = (corr + 1.0f) * 0.5f;
        const int midX = meter.getCentreX();
        const int valX = meter.getX() + static_cast<int>(norm * static_cast<float>(meter.getWidth()));
        g.setColour(corr >= 0.0f ? MixLens::Palette::statusGreen : MixLens::Palette::alertRed);
        g.fillRoundedRectangle(static_cast<float>(std::min(midX, valX)), static_cast<float>(meter.getY()),
                               static_cast<float>(std::abs(valX - midX)), static_cast<float>(meter.getHeight()), 3.0f);

        g.setColour(MixLens::Palette::textMuted);
        g.drawText(juce::String(corr, 2), meter.getRight() + 8, y, 44, 20, juce::Justification::centredRight);
    }
}
