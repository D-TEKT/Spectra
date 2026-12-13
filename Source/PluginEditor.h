#pragma once
#include "PluginProcessor.h"
#include "WaveformView.h"
#include "SpectrumView.h"
#include "StereoView.h"
#include "LoudnessView.h"

// Horizontal bar: waveform | spectrum | stereo | loudness
class SpectraEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SpectraEditor (SpectraProcessor&);
    ~SpectraEditor() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    SpectraProcessor& proc;
    WaveformView waveform;
    SpectrumView spectrum;
    StereoView stereo;
    LoudnessView loudnessView;

    std::vector<float> bufL, bufR;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectraEditor)
};
