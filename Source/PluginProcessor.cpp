#include "PluginProcessor.h"
#include "PluginEditor.h"

SpectraProcessor::SpectraProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    fifoL.resize (fifoSize);
    fifoR.resize (fifoSize);
}

bool SpectraProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void SpectraProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);
    loudness.prepare (sampleRate);

    preparedBlockSize = juce::jmax (64, samplesPerBlock);
    // 4x oversampling for true peak (2 stages of 2x)
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, false);
    oversampler->initProcessing ((size_t) preparedBlockSize);
    oversampler->reset();

    overZero[0] = overZero[1] = false;
    fifo.reset();
}

void SpectraProcessor::measureTruePeak (const float* const* chans, int numChans, int numSamples)
{
    juce::dsp::AudioBlock<const float> block (chans, (size_t) numChans, (size_t) numSamples);
    auto up = oversampler->processSamplesUp (block);

    float peak = 0.0f;
    for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
    {
        const float* d = up.getChannelPointer (ch);
        bool& over = overZero[ch];
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const float a = std::abs (d[i]);
            peak = juce::jmax (peak, a);
            if (a > 1.0f) { if (! over) { over = true; clipCount.fetch_add (1); } }
            else if (a < 0.98f) over = false; // small hysteresis so one clip counts once
        }
    }

    const float db = juce::Decibels::gainToDecibels (peak, -200.0f);
    float prev = truePeakMaxDb.load();
    while (db > prev && ! truePeakMaxDb.compare_exchange_weak (prev, db)) {}
}

void SpectraProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (resetRequested.exchange (false))
    {
        loudness.resetIntegrated();
        truePeakMaxDb.store (-std::numeric_limits<float>::infinity());
        clipCount.store (0);
    }

    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels());
    const int n = buffer.getNumSamples();
    if (numCh == 0 || n == 0) return;

    const float* L = buffer.getReadPointer (0);
    const float* R = buffer.getReadPointer (numCh > 1 ? 1 : 0);

    loudness.process (L, R, n);

    // true peak in chunks the oversampler was prepared for
    for (int start = 0; start < n; start += preparedBlockSize)
    {
        const int len = juce::jmin (preparedBlockSize, n - start);
        const float* chans[2] = { L + start, R + start };
        measureTruePeak (chans, 2, len);
    }

    // hand audio to the meters on screen (dropped if the window is closed and the fifo is full)
    int s1, z1, s2, z2;
    fifo.prepareToWrite (n, s1, z1, s2, z2);
    if (z1 > 0) { std::copy (L, L + z1, fifoL.data() + s1); std::copy (R, R + z1, fifoR.data() + s1); }
    if (z2 > 0) { std::copy (L + z1, L + z1 + z2, fifoL.data() + s2); std::copy (R + z1, R + z1 + z2, fifoR.data() + s2); }
    fifo.finishedWrite (z1 + z2);
}

int SpectraProcessor::pullSamples (float* left, float* right, int maxSamples)
{
    int s1, z1, s2, z2;
    fifo.prepareToRead (maxSamples, s1, z1, s2, z2);
    if (z1 > 0) { std::copy_n (fifoL.data() + s1, z1, left); std::copy_n (fifoR.data() + s1, z1, right); }
    if (z2 > 0) { std::copy_n (fifoL.data() + s2, z2, left + z1); std::copy_n (fifoR.data() + s2, z2, right + z1); }
    fifo.finishedRead (z1 + z2);
    return z1 + z2;
}

void SpectraProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree state ("Spectra");
    state.setProperty ("waveformSeconds", waveformSeconds.load(), nullptr);
    state.setProperty ("width",  editorWidth.load(),  nullptr);
    state.setProperty ("height", editorHeight.load(), nullptr);
    juce::MemoryOutputStream out (dest, false);
    state.writeToStream (out);
}

void SpectraProcessor::setStateInformation (const void* data, int size)
{
    auto state = juce::ValueTree::readFromData (data, (size_t) size);
    if (! state.isValid()) return;
    waveformSeconds.store ((int) state.getProperty ("waveformSeconds", 4));
    editorWidth.store  ((int) state.getProperty ("width",  1180));
    editorHeight.store ((int) state.getProperty ("height", 190));
}

juce::AudioProcessorEditor* SpectraProcessor::createEditor() { return new SpectraEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpectraProcessor(); }
