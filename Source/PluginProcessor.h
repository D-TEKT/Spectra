#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Loudness.h"

// Spectra: a metering plugin. Audio passes through untouched.
class SpectraProcessor : public juce::AudioProcessor
{
public:
    SpectraProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Spectra"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- read by the editor ----
    spectra::LoudnessMeter loudness;
    std::atomic<float> truePeakMaxDb { -std::numeric_limits<float>::infinity() };
    std::atomic<int>   clipCount { 0 };
    std::atomic<bool>  resetRequested { false };
    std::atomic<double> currentSampleRate { 44100.0 };

    // Copies up to maxSamples of the newest audio for the meters; returns how many.
    int pullSamples (float* left, float* right, int maxSamples);

    // remembered settings
    std::atomic<int> waveformSeconds { 4 };
    std::atomic<int> editorWidth { 1180 }, editorHeight { 190 };

private:
    void measureTruePeak (const float* const* chans, int numChans, int numSamples);

    static constexpr int fifoSize = 1 << 16;
    juce::AbstractFifo fifo { fifoSize };
    std::vector<float> fifoL, fifoR;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    int preparedBlockSize = 0;
    bool overZero[2] { false, false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectraProcessor)
};
