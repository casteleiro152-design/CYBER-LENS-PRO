#pragma once

#include "MixLensCommon.h"

namespace MixLens
{
    class SpectrumAnalyzer
    {
    public:
        static constexpr int kFFTOrder = 11; // 2048-point FFT
        static constexpr int kFFTSize = 1 << kFFTOrder;

        SpectrumAnalyzer();

        void prepare(double sampleRate) noexcept;
        void reset() noexcept;

        // Real-time safe: no allocations, no locks
        void pushBlock(const float* left, const float* right, int numSamples) noexcept;

        const std::array<float, kNumBands>& getSmoothedBandsDb() const noexcept { return smoothedBandsDb; }
        float getRmsDb() const noexcept { return currentRmsDb; }
        float getPeakDb() const noexcept { return currentPeakDb; }
        float getPhaseCorrelation() const noexcept { return currentPhaseCorr; }
        float getDominantFreqHz() const noexcept { return dominantFreqHz; }

        int getLatencySamples() const noexcept { return 0; } // Analysis is side-branch, zero audio path latency

    private:
        void computeFrame() noexcept;
        void rebuildBinMapping() noexcept;

        juce::dsp::FFT fft { kFFTOrder };
        juce::dsp::WindowingFunction<float> window { static_cast<size_t>(kFFTSize), juce::dsp::WindowingFunction<float>::hann };

        double sampleRate = 48000.0;
        std::array<float, kFFTSize> fifo {};
        std::array<float, kFFTSize * 2> fftData {};
        int fifoIndex = 0;

        std::array<int, kNumBands> bandStartBin {};
        std::array<int, kNumBands> bandEndBin {};
        std::array<float, kNumBands> smoothedBandsDb {};

        float currentRmsDb = kMinDb;
        float currentPeakDb = kMinDb;
        float currentPhaseCorr = 1.0f;
        float dominantFreqHz = 1000.0f;
    };
}
