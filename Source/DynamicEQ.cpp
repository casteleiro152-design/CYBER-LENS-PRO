#include "DynamicEQ.h"

namespace MixLens
{
    DynamicEQ::DynamicEQ()
    {
        reset();
    }

    void DynamicEQ::prepare(double newSampleRate, int /*maxBlockSize*/, int /*numChannels*/)
    {
        sampleRate = (newSampleRate > 8000.0) ? newSampleRate : 48000.0;
        smoothedDuckGain.reset(sampleRate, 0.02);
        smoothedDeltaMix.reset(sampleRate, 0.02);
        reset();
    }

    void DynamicEQ::reset() noexcept
    {
        for (auto& f : filters)
            f.reset();
        smoothedBandGainDb.fill(0.0f);
        smoothedDuckGain.setCurrentAndTargetValue(1.0f);
        smoothedDeltaMix.setCurrentAndTargetValue(0.0f);
        currentTotalReductionDb.store(0.0f, std::memory_order_relaxed);
    }

    void DynamicEQ::process(juce::AudioBuffer<float>& buffer,
                            const CorrectionCommand& command,
                            bool localBypass,
                            bool deltaSolo) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = std::min(2, buffer.getNumChannels());
        if (numSamples <= 0 || numChannels <= 0)
            return;

        const bool active = command.enabled && !localBypass;
        const float blockTimeMs = (static_cast<float>(numSamples) / static_cast<float>(sampleRate)) * 1000.0f;
        const float attackCoeff = 1.0f - std::exp(-blockTimeMs / std::max(5.0f, command.attackMs));
        const float releaseCoeff = 1.0f - std::exp(-blockTimeMs / std::max(20.0f, command.releaseMs));

        const bool useEQ = active && (command.mode == UnmaskMode::DynamicEQ || command.mode == UnmaskMode::EQPlusDuck);
        const bool useDuck = active && (command.mode == UnmaskMode::Ducking || command.mode == UnmaskMode::EQPlusDuck);

        float deepestReductionDb = 0.0f;
        float mainFreq = 1000.0f;
        float mainQ = 1.4f;

        for (int b = 0; b < kMaxDynamicBands; ++b)
        {
            const auto& bandCmd = command.bands[static_cast<size_t>(b)];
            const float targetDb = (useEQ && bandCmd.active)
                                       ? std::clamp(bandCmd.targetReductionDb, command.globalAmountDb, 0.0f)
                                       : 0.0f;

            float& curDb = smoothedBandGainDb[static_cast<size_t>(b)];
            const float coeff = (targetDb < curDb) ? attackCoeff : releaseCoeff;
            curDb += coeff * (targetDb - curDb);

            filters[static_cast<size_t>(b)].setPeaking(sampleRate, bandCmd.freqHz, bandCmd.q, curDb);

            if (curDb < deepestReductionDb)
            {
                deepestReductionDb = curDb;
                mainFreq = bandCmd.freqHz;
                mainQ = bandCmd.q;
            }
        }

        const float targetDuckDb = useDuck ? std::clamp(command.duckGainDb, command.globalAmountDb, 0.0f) : 0.0f;
        smoothedDuckGain.setTargetValue(juce::Decibels::decibelsToGain(targetDuckDb));
        smoothedDeltaMix.setTargetValue((deltaSolo && !localBypass) ? 1.0f : 0.0f);

        if (targetDuckDb < deepestReductionDb)
            deepestReductionDb = targetDuckDb;

        currentTotalReductionDb.store(deepestReductionDb, std::memory_order_relaxed);
        primaryActiveFreqHz.store(mainFreq, std::memory_order_relaxed);
        primaryActiveQ.store(mainQ, std::memory_order_relaxed);

        for (int i = 0; i < numSamples; ++i)
        {
            const float duckGain = smoothedDuckGain.getNextValue();
            const float deltaMix = smoothedDeltaMix.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float dry = buffer.getSample(ch, i);
                float s = dry;
                for (int b = 0; b < kMaxDynamicBands; ++b)
                {
                    if (std::abs(smoothedBandGainDb[static_cast<size_t>(b)]) >= 0.05f)
                        s = filters[static_cast<size_t>(b)].processSample(s, ch);
                }
                const float wet = s * duckGain;
                const float diff = dry - wet;
                buffer.setSample(ch, i, wet * (1.0f - deltaMix) + diff * deltaMix);
            }
        }
    }
}
