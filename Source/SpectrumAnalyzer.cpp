#include "SpectrumAnalyzer.h"

namespace MixLens
{
    SpectrumAnalyzer::SpectrumAnalyzer()
    {
        reset();
        rebuildBinMapping();
    }

    void SpectrumAnalyzer::prepare(double newSampleRate) noexcept
    {
        sampleRate = (newSampleRate > 8000.0) ? newSampleRate : 48000.0;
        reset();
        rebuildBinMapping();
    }

    void SpectrumAnalyzer::reset() noexcept
    {
        fifo.fill(0.0f);
        fftData.fill(0.0f);
        smoothedBandsDb.fill(kMinDb);
        fifoIndex = 0;
        currentRmsDb = kMinDb;
        currentPeakDb = kMinDb;
        currentPhaseCorr = 1.0f;
        dominantFreqHz = 1000.0f;
    }

    void SpectrumAnalyzer::rebuildBinMapping() noexcept
    {
        const double binWidth = sampleRate / static_cast<double>(kFFTSize);
        const int maxBin = kFFTSize / 2 - 1;

        for (int b = 0; b < kNumBands; ++b)
        {
            const float fLow = (b == 0) ? kMinFreqHz : std::sqrt(bandIndexToFreq(b - 1) * bandIndexToFreq(b));
            const float fHigh = (b == kNumBands - 1) ? kMaxFreqHz : std::sqrt(bandIndexToFreq(b) * bandIndexToFreq(b + 1));

            int startBin = static_cast<int>(std::floor(fLow / binWidth));
            int endBin = static_cast<int>(std::ceil(fHigh / binWidth));
            startBin = std::clamp(startBin, 1, maxBin);
            endBin = std::clamp(endBin, startBin, maxBin);

            bandStartBin[static_cast<size_t>(b)] = startBin;
            bandEndBin[static_cast<size_t>(b)] = endBin;
        }
    }

    void SpectrumAnalyzer::pushBlock(const float* left, const float* right, int numSamples) noexcept
    {
        if (left == nullptr || numSamples <= 0)
            return;

        float sumSq = 0.0f;
        float peak = 0.0f;
        float sumLR = 0.0f;
        float sumL2 = 0.0f;
        float sumR2 = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float l = left[i];
            const float r = (right != nullptr) ? right[i] : l;
            const float mono = 0.5f * (l + r);

            sumSq += mono * mono;
            peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
            sumLR += l * r;
            sumL2 += l * l;
            sumR2 += r * r;

            fifo[static_cast<size_t>(fifoIndex++)] = mono;
            if (fifoIndex >= kFFTSize)
            {
                computeFrame();
                // 50% overlap STFT shift
                constexpr int half = kFFTSize / 2;
                std::memmove(fifo.data(), fifo.data() + half, static_cast<size_t>(half) * sizeof(float));
                fifoIndex = half;
            }
        }

        const float rms = std::sqrt(sumSq / static_cast<float>(numSamples) + 1.0e-12f);
        const float rmsDb = juce::Decibels::gainToDecibels(rms, kMinDb);
        const float peakDb = juce::Decibels::gainToDecibels(peak + 1.0e-12f, kMinDb);

        currentRmsDb = 0.8f * currentRmsDb + 0.2f * rmsDb;
        currentPeakDb = std::max(peakDb, currentPeakDb - 0.5f);

        const float denom = std::sqrt(sumL2 * sumR2) + 1.0e-12f;
        const float corr = (sumL2 + sumR2 > 1.0e-9f) ? std::clamp(sumLR / denom, -1.0f, 1.0f) : 1.0f;
        currentPhaseCorr = 0.85f * currentPhaseCorr + 0.15f * corr;
    }

    void SpectrumAnalyzer::computeFrame() noexcept
    {
        std::copy(fifo.begin(), fifo.end(), fftData.begin());
        std::fill(fftData.begin() + kFFTSize, fftData.end(), 0.0f);

        window.multiplyWithWindowingTable(fftData.data(), static_cast<size_t>(kFFTSize));
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        const float normFactor = 2.0f / static_cast<float>(kFFTSize);
        float maxBandDb = kMinDb;
        int maxBandIdx = 0;

        for (int b = 0; b < kNumBands; ++b)
        {
            const int sBin = bandStartBin[static_cast<size_t>(b)];
            const int eBin = bandEndBin[static_cast<size_t>(b)];

            float energySum = 0.0f;
            int count = 0;
            for (int bin = sBin; bin <= eBin; ++bin)
            {
                const float mag = fftData[static_cast<size_t>(bin)] * normFactor;
                energySum += mag * mag;
                ++count;
            }

            const float avgMag = std::sqrt(energySum / static_cast<float>(std::max(1, count)) + 1.0e-12f);
            const float db = std::clamp(juce::Decibels::gainToDecibels(avgMag, kMinDb), kMinDb, kMaxDb);

            // Fast attack, smooth release temporal smoothing
            float& prev = smoothedBandsDb[static_cast<size_t>(b)];
            const float coeff = (db > prev) ? 0.55f : 0.18f;
            prev = prev + coeff * (db - prev);

            if (prev > maxBandDb)
            {
                maxBandDb = prev;
                maxBandIdx = b;
            }
        }

        dominantFreqHz = bandIndexToFreq(maxBandIdx);
    }
}
