#pragma once

#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <cstring>

namespace MixLens
{
    static constexpr int kMaxTracks = 32;
    static constexpr int kNumBands = 128;
    static constexpr int kMaxDynamicBands = 4;
    static constexpr int kMaxTopConflicts = 5;
    static constexpr int kHistoryFrames = 64;
    static constexpr float kMinFreqHz = 20.0f;
    static constexpr float kMaxFreqHz = 20000.0f;
    static constexpr float kMinDb = -72.0f;
    static constexpr float kMaxDb = 0.0f;

    enum class PluginMode : int
    {
        TrackNode = 0,
        MasterHub = 1
    };

    enum class TrackRole : int
    {
        Instrument = 0,
        Vocal = 1,
        Bass = 2,
        Kick = 3,
        Snare = 4,
        Guitar = 5,
        Keys = 6,
        Pads = 7,
        Drums = 8,
        Strings = 9,
        Winds = 10
    };

    enum class UnmaskMode : int
    {
        DynamicEQ = 0,
        Ducking = 1,
        EQPlusDuck = 2
    };

    enum class PriorityProfile : int
    {
        VocalPriority = 0,
        BassPriority = 1,
        KickPriority = 2,
        SnarePriority = 3,
        CustomPriority = 4
    };

    enum class ConflictSeverity : int
    {
        Low = 0,
        Medium = 1,
        High = 2
    };

    inline float bandIndexToFreq(int bandIndex) noexcept
    {
        const float t = static_cast<float>(std::clamp(bandIndex, 0, kNumBands - 1)) / static_cast<float>(kNumBands - 1);
        return kMinFreqHz * std::pow(kMaxFreqHz / kMinFreqHz, t);
    }

    inline int freqToBandIndex(float freqHz) noexcept
    {
        const float clamped = std::clamp(freqHz, kMinFreqHz, kMaxFreqHz);
        const float t = std::log(clamped / kMinFreqHz) / std::log(kMaxFreqHz / kMinFreqHz);
        return std::clamp(static_cast<int>(std::round(t * static_cast<float>(kNumBands - 1))), 0, kNumBands - 1);
    }

    inline const char* roleToString(TrackRole role) noexcept
    {
        switch (role)
        {
            case TrackRole::Vocal:      return "Vocal";
            case TrackRole::Bass:       return "Bass";
            case TrackRole::Kick:       return "Kick";
            case TrackRole::Snare:      return "Snare";
            case TrackRole::Guitar:     return "Guitar";
            case TrackRole::Keys:       return "Keys (Teclados)";
            case TrackRole::Pads:       return "Pads";
            case TrackRole::Drums:      return "Drums";
            case TrackRole::Strings:    return "Strings (Cuerdas)";
            case TrackRole::Winds:      return "Winds (Vientos)";
            case TrackRole::Instrument:
            default:                    return "Instrumento";
        }
    }

    struct DynamicBandCommand
    {
        bool active = false;
        float freqHz = 1000.0f;
        float q = 1.4f;
        float targetReductionDb = 0.0f; // negative value e.g. -3.5f
    };

    struct CorrectionCommand
    {
        bool enabled = false;
        UnmaskMode mode = UnmaskMode::DynamicEQ;
        float globalAmountDb = 0.0f;     // max reduction e.g. -6.0f
        float sensitivity = 0.7f;        // 0..1
        float rangeOctaves = 2.0f;       // 0.5..4.0
        float attackMs = 30.0f;
        float releaseMs = 120.0f;
        float duckGainDb = 0.0f;         // negative dB for broadband ducking
        std::array<DynamicBandCommand, kMaxDynamicBands> bands {};
        uint64_t timestampMs = 0;
    };

    struct TrackTelemetry
    {
        uint64_t instanceId = 0;
        char trackName[64] = { 0 };
        TrackRole role = TrackRole::Instrument;
        bool active = false;
        bool bypassed = false;
        bool excluded = false;
        float rmsDb = kMinDb;
        float peakDb = kMinDb;
        float phaseCorrelation = 1.0f; // -1..+1
        float activeReductionDb = 0.0f;
        float primaryFreqHz = 1000.0f;
        std::array<float, kNumBands> spectrumDb {};
        uint64_t lastHeartbeatMs = 0;

        void setName(const juce::String& name) noexcept
        {
            std::memset(trackName, 0, sizeof(trackName));
            auto utf8 = name.toRawUTF8();
            std::strncpy(trackName, utf8, sizeof(trackName) - 1);
        }

        juce::String getName() const
        {
            return juce::String::fromUTF8(trackName);
        }
    };

    struct ConflictInfo
    {
        bool valid = false;
        uint64_t priorityTrackId = 0;
        uint64_t competingTrackId = 0;
        char priorityName[64] = { 0 };
        char competingName[64] = { 0 };
        float lowFreqHz = 0.0f;
        float highFreqHz = 0.0f;
        float centerFreqHz = 1000.0f;
        float heuristicScorePct = 0.0f; // 0..100 heuristic masking score
        ConflictSeverity severity = ConflictSeverity::Low;
        float suggestedCutDb = 0.0f;
        float suggestedQ = 1.4f;
        bool isPhaseIssue = false;
    };

    struct EQSuggestion
    {
        bool valid = false;
        uint64_t targetTrackId = 0;
        char targetTrackName[64] = { 0 };
        float freqHz = 1000.0f;
        float gainDb = -3.0f;
        float q = 1.4f;
        bool isHighPass = false;
    };

    struct HubAnalysisSnapshot
    {
        int connectedTracks = 0;
        int highConflicts = 0;
        int mediumConflicts = 0;
        float totalUnmaskDb = 0.0f;
        bool duplicateHubDetected = false;
        std::array<ConflictInfo, kMaxTopConflicts> topConflicts {};
        std::array<EQSuggestion, 4> suggestions {};
        std::array<float, kNumBands> conflictHeatmap {}; // 0..1 per band
        bool hasSessionSummary = false;
        char sessionSummary[160] = { 0 };
    };
}
