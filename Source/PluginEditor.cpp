#include "PluginEditor.h"

SpectraEditor::SpectraEditor (SpectraProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    bufL.resize (1 << 16);
    bufR.resize (1 << 16);

    waveform.setSeconds (proc.waveformSeconds.load());
    waveform.onSecondsChanged = [this] (int s) { proc.waveformSeconds.store (s); };

    loudnessView.onReset  = [this] { proc.resetRequested.store (true); };
    loudnessView.onFreeze = [this] (bool) { waveform.repaint(); };

    addAndMakeVisible (waveform);
    addAndMakeVisible (spectrum);
    addAndMakeVisible (stereo);
    addAndMakeVisible (loudnessView);

    setResizable (true, true);
    setResizeLimits (760, 130, 3200, 600);
    setSize (proc.editorWidth.load(), proc.editorHeight.load());

    startTimerHz (60);
}

void SpectraEditor::paint (juce::Graphics& g)
{
    g.fillAll (spectra::theme::bg);
}

void SpectraEditor::resized()
{
    proc.editorWidth.store (getWidth());
    proc.editorHeight.store (getHeight());

    auto r = getLocalBounds().reduced (6);
    const int gap = 6;

    loudnessView.setBounds (r.removeFromRight (250));
    r.removeFromRight (gap);
    stereo.setBounds (r.removeFromRight (juce::jmax (110, r.getHeight() - 6)));
    r.removeFromRight (gap);

    const int half = (r.getWidth() - gap) / 2;
    waveform.setBounds (r.removeFromLeft (half));
    r.removeFromLeft (gap);
    spectrum.setBounds (r);
}

void SpectraEditor::timerCallback()
{
    const double fs = proc.currentSampleRate.load();
    const int n = proc.pullSamples (bufL.data(), bufR.data(), (int) bufL.size());

    if (loudnessView.isFrozen())
        return; // keep draining the audio, but leave every meter as it is

    if (n > 0)
    {
        waveform.push (bufL.data(), bufR.data(), n, fs);
        spectrum.push (bufL.data(), bufR.data(), n);
        stereo.push (bufL.data(), bufR.data(), n, fs);
    }

    spectrum.update (fs);
    stereo.update();
    waveform.repaint();

    loudnessView.setValues (proc.loudness.momentary.load(),
                            proc.loudness.shortTerm.load(),
                            proc.loudness.integrated.load(),
                            proc.truePeakMaxDb.load(),
                            proc.clipCount.load());
}
