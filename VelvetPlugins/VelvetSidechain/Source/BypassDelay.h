#pragma once
// Bypass that keeps the reported latency: the dry signal is delayed by the same number of samples
// as the processed one, so switching bypass never shifts the track against the others.

#include <juce_audio_basics/juce_audio_basics.h>

struct BypassDelay
{
    void prepare (int channels, int maxDelay)
    {
        buf.setSize (channels, juce::jmax (1, maxDelay) + 1);
        buf.clear();
        pos = 0;
    }

    // main: the first 'channels' channels of the buffer (the main bus), processed in place
    void process (juce::AudioBuffer<float>& b, int channels, int delay)
    {
        channels = juce::jmin (channels, b.getNumChannels(), buf.getNumChannels());
        const int size = buf.getNumSamples();
        delay = juce::jlimit (0, size - 1, delay);
        if (delay == 0 || channels == 0) return;
        const int n = b.getNumSamples();
        int p = pos;
        for (int i = 0; i < n; ++i)
        {
            const int rd = (p - delay + size) % size;
            for (int c = 0; c < channels; ++c)
            {
                float* d = buf.getWritePointer (c);
                const float x = b.getSample (c, i);
                d[p] = x;
                b.setSample (c, i, d[rd]);
            }
            p = (p + 1) % size;
        }
        pos = p;
    }

    juce::AudioBuffer<float> buf;
    int pos = 0;
};
