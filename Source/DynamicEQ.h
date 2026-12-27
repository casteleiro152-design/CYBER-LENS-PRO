#pragma once

#include "MixLensCommon.h"

namespace MixLens
{
    class DynamicEQ
    {
    public:
        DynamicEQ();

        void prepare(double sampleRate, int maxBlockSize, int numChannels);
        void reset() noexcept;

        // Real-time safe processing
        void process(juce::AudioBuffer<float>& buffer,
                     const CorrectionCommand& command,
                     bool localBypass,
                     bool deltaSolo = false) noexcept;

        float getCurrentReductionDb() const noexcept { return currentTotalReductionDb.load(std::memory_order_relaxed); }
        float getPrimaryActiveFreqHz() const noexcept { return primaryActiveFreqHz.load(std::memory_order_relaxed); }
        float getPrimaryActiveQ() const noexcept { return primaryActiveQ.load(std::memory_order_relaxed); }

    private:
        struct BiquadState
        {
            float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
            float a1 = 0.0f, a2 = 0.0f;
            float z1[2] = { 0.0f, 0.0f };
            float z2[2] = { 0.0f, 0.0f };

            void reset() noexcept
            {
                z1[0] = z1[1] = 0.0f;
                z2[0] = z2[1] = 0.0f;
            }

            void setPeaking(double sampleRate, float freqHz, float q, float gainDb) noexcept
            {
                const float clampedFreq = std::clamp(freqHz, 25.0f, static_cast<float>(sampleRate * 0.45));
                const float clampedQ = std::clamp(q, 0.35f, 8.0f);
                const float clampedGain = std::clamp(gainDb, -18.0f, 6.0f);

                if (std::abs(clampedGain) < 0.05f)
                {
                    b0 = 1.0f; b1 = 0.0f; b2 = 0.0f;
                    a1 = 0.0f; a2 = 0.0f;
                    return;
                }

                const float A = std::pow(10.0f, clampedGain / 40.0f);
                const float w0 = 2.0f * juce::MathConstants<float>::pi * clampedFreq / static_cast<float>(sampleRate);
                const float cosW0 = std::cos(w0);
                const float sinW0 = std::sin(w0);
                const float alpha = sinW0 / (2.0f * clampedQ);

                const float a0 = 1.0f + alpha / A;
                b0 = (1.0f + alpha * A) / a0;
                b1 = (-2.0f * cosW0) / a0;
                b2 = (1.0f - alpha * A) / a0;
                a1 = (-2.0f * cosW0) / a0;
                a2 = (1.0f - alpha / A) / a0;
            }

            inline float processSample(float x, int ch) noexcept
            {
                const int c = (ch == 0) ? 0 : 1;
                const float y = b0 * x + z1[c];
                z1[c] = b1 * x - a1 * y + z2[c];
                z2[c] = b2 * x - a2 * y;
                return y;
            }
        };

        double sampleRate = 48000.0;
        std::array<BiquadState, kMaxDynamicBands> filters {};
        std::array<float, kMaxDynamicBands> smoothedBandGainDb {};
        juce::SmoothedValue<float> smoothedDuckGain { 1.0f };
        juce::SmoothedValue<float> smoothedDeltaMix { 0.0f };

        std::atomic<float> currentTotalReductionDb { 0.0f };
        std::atomic<float> primaryActiveFreqHz { 1000.0f };
        std::atomic<float> primaryActiveQ { 1.4f };
    };
}
