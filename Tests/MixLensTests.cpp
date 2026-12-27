#include <iostream>
#include <cmath>
#include <cassert>
#include "../Source/MixLensCommon.h"
#include "../Source/SpectrumAnalyzer.h"
#include "../Source/DynamicEQ.h"
#include "../Source/ConflictDetector.h"
#include "../Source/CommunicationManager.h"

using namespace MixLens;

static void testSpectrumAnalyzer()
{
    SpectrumAnalyzer analyzer;
    const double sr = 48000.0;
    analyzer.prepare(sr);

    constexpr int numSamples = 4096;
    std::array<float, numSamples> buf {};
    const float freq = 1000.0f;
    for (int i = 0; i < numSamples; ++i)
        buf[static_cast<size_t>(i)] = 0.5f * std::sin(2.0f * juce::MathConstants<float>::pi * freq * static_cast<float>(i) / static_cast<float>(sr));

    analyzer.pushBlock(buf.data(), buf.data(), numSamples);

    const float dom = analyzer.getDominantFreqHz();
    assert(dom > 750.0f && dom < 1300.0f);
    assert(analyzer.getPhaseCorrelation() > 0.9f);
    std::cout << "[PASS] SpectrumAnalyzer (dominant=" << dom << " Hz, corr=" << analyzer.getPhaseCorrelation() << ")\n";
}

static void testDynamicEQ()
{
    DynamicEQ eq;
    const double sr = 48000.0;
    eq.prepare(sr, 512, 2);

    juce::AudioBuffer<float> buf(2, 512);
    for (int i = 0; i < 512; ++i)
    {
        const float s = 0.5f * std::sin(2.0f * juce::MathConstants<float>::pi * 3000.0f * static_cast<float>(i) / static_cast<float>(sr));
        buf.setSample(0, i, s);
        buf.setSample(1, i, s);
    }

    CorrectionCommand cmd {};
    cmd.enabled = true;
    cmd.mode = UnmaskMode::DynamicEQ;
    cmd.globalAmountDb = -6.0f;
    cmd.attackMs = 5.0f;
    cmd.releaseMs = 50.0f;
    cmd.bands[0] = { true, 3000.0f, 1.4f, -6.0f };

    // Run several blocks so smoothing settles
    for (int iter = 0; iter < 10; ++iter)
        eq.process(buf, cmd, false);

    assert(eq.getCurrentReductionDb() < -1.0f);
    std::cout << "[PASS] DynamicEQ (reduction=" << eq.getCurrentReductionDb() << " dB)\n";
}

static void testConflictDetector()
{
    ConflictDetector detector;
    std::array<TrackTelemetry, kMaxTracks> tracks {};
    std::array<CorrectionCommand, kMaxTracks> cmds {};
    HubAnalysisSnapshot snap {};

    tracks[0].instanceId = 1;
    tracks[0].setName("Vocal");
    tracks[0].role = TrackRole::Vocal;
    tracks[0].rmsDb = -14.0f;
    tracks[0].spectrumDb.fill(-65.0f);

    tracks[1].instanceId = 2;
    tracks[1].setName("Guitar L");
    tracks[1].role = TrackRole::Guitar;
    tracks[1].rmsDb = -15.0f;
    tracks[1].spectrumDb.fill(-65.0f);

    // Inject overlapping energy around 3 kHz
    const int targetBand = freqToBandIndex(3000.0f);
    for (int b = targetBand - 4; b <= targetBand + 4; ++b)
    {
        tracks[0].spectrumDb[static_cast<size_t>(b)] = -12.0f;
        tracks[1].spectrumDb[static_cast<size_t>(b)] = -13.0f;
    }

    for (int iter = 0; iter < 8; ++iter)
    {
        detector.analyze(tracks, 2, 1, true, UnmaskMode::DynamicEQ, -6.0f, 0.8f, 2.0f, 20.0f, 120.0f, snap, cmds);
    }

    assert(snap.topConflicts[0].valid);
    assert(snap.topConflicts[0].heuristicScorePct > 30.0f);
    assert(cmds[1].enabled);
    std::cout << "[PASS] ConflictDetector (topScore=" << snap.topConflicts[0].heuristicScorePct << "%)\n";
}

static void testCommunicationManager()
{
    auto& comm = CommunicationManager::getInstance();
    comm.resetAllForTests();

    const uint64_t hubId = comm.generateUniqueInstanceId();
    const uint64_t trackId = comm.generateUniqueInstanceId();

    assert(comm.registerMasterHub(hubId));
    assert(comm.isMasterHubActive());

    const int slot = comm.registerTrackNode(trackId);
    assert(slot >= 0);

    TrackTelemetry tel {};
    tel.instanceId = trackId;
    tel.setName("Vocal");
    tel.rmsDb = -18.0f;
    comm.publishTelemetry(slot, tel);

    std::array<TrackTelemetry, kMaxTracks> collected {};
    std::array<int, kMaxTracks> slotMap {};
    const int count = comm.collectActiveTrackTelemetries(collected, slotMap);
    assert(count == 1);
    assert(collected[0].instanceId == trackId);

    CorrectionCommand cmd {};
    cmd.enabled = true;
    cmd.globalAmountDb = -4.0f;
    comm.dispatchCommand(slot, cmd);

    CorrectionCommand received {};
    assert(comm.readCommand(slot, received));
    assert(received.enabled && std::abs(received.globalAmountDb + 4.0f) < 0.01f);

    comm.unregisterTrackNode(slot, trackId);
    comm.unregisterMasterHub(hubId);
    std::cout << "[PASS] CommunicationManager\n";
}

int main()
{
    testSpectrumAnalyzer();
    testDynamicEQ();
    testConflictDetector();
    testCommunicationManager();
    std::cout << "All MixLens Pro automated tests passed!\n";
    return 0;
}
