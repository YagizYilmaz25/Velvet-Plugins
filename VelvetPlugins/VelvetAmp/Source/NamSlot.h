#pragma once

// Velvet Amp – one Neural Amp Modeler slot (amp or pedal).
// Models are loaded and pre-warmed on a background thread and handed to the audio thread
// lock-free; the old model is freed on the message thread. If the audio device does not run at
// the model's training rate (normally 48 kHz), audio is resampled around the model with a
// Lanczos resampler so the capture sounds exactly as it was trained.

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <memory>
#include <vector>
#include "NAM/get_dsp.h"
#include "NAM/model_config.h"
#include "NAM/wavenet/model.h"
#include "NAM/lstm.h"
#include "NAM/convnet.h"
#include "NAM/linear.h"
#include "NAM/sequential.h"
#include "NAM/container.h"
#include "NAM/dsp.h"
#include "NAM/activations.h"
// constants the resampler expects from the iPlug2 framework it was taken from
namespace iplug { constexpr double PI = 3.14159265358979323846; }
#ifndef DEFAULT_BLOCK_SIZE
 #define DEFAULT_BLOCK_SIZE 512
#endif
#include "ResamplingContainer/ResamplingContainer.h"

namespace va
{

class NamSlot : private juce::Timer
{
public:
    struct Model
    {
        std::unique_ptr<nam::DSP> dsp;
        std::unique_ptr<dsp::ResamplingContainer<float, 1, 12>> resampler;   // null when rates match
        float normGain = 1.0f;     // brings the capture to a common loudness
        bool cabIncluded = false;
        int latency = 0;
        juce::String id, name;
    };

    NamSlot() { ensureParsers(); nam::activations::Activation::enable_fast_tanh(); startTimerHz (4); }

    // NAM registers each architecture from a static object in its own .cpp file. In a static library
    // (the plugin's shared code) MSVC drops object files nothing refers to, so those registrations never
    // ran on Windows and every capture failed with "no config parser". Register them here explicitly.
    static void ensureParsers()
    {
        static const bool done = []
        {
            auto& r = nam::ConfigParserRegistry::instance();
            auto add = [&r] (const char* name, nam::ConfigParserFunction f) { if (! r.has (name)) r.registerParser (name, std::move (f)); };
            add ("WaveNet", nam::wavenet::create_config);
            add ("LSTM", nam::lstm::create_config);
            add ("ConvNet", nam::convnet::create_config);
            add ("Linear", nam::linear::create_config);
            add ("Sequential", nam::sequential::create_config);
            add ("SlimmableContainer", nam::container::create_config);
            return true;
        }();
        juce::ignoreUnused (done);
    }
    ~NamSlot() override { stopTimer(); pool.removeAllJobs (true, 4000); delete pending.exchange (nullptr); delete current; delete retired.exchange (nullptr); }

    void prepare (double hostRate, int maxBlock)
    {
        hostSr = hostRate; blockSize = juce::jmax (16, maxBlock);
        scratch.assign ((size_t) blockSize, 0.0f);
        if (currentId.isNotEmpty() && lastFile.existsAsFile()) load (lastFile, currentId, currentName, lastNormDb, lastCab);   // rebuild for the new rate
    }

    // id: a stable key stored in the session (library-relative path or absolute path)
    void load (const juce::File& file, const juce::String& id, const juce::String& name, float outDb, bool cab)
    {
        lastFile = file; currentId = id; currentName = name; lastNormDb = outDb; lastCab = cab;
        loading.store (true);
        clearRequested.store (false);
        const double sr = hostSr; const int bs = blockSize;
        const int ticket = ++loadTicket;
        pool.addJob ([this, file, id, name, outDb, cab, sr, bs, ticket]
        {
            auto m = std::make_unique<Model>();
            try
            {
                m->dsp = nam::get_dsp (std::filesystem::path (file.getFullPathName().toWideCharPointer()));
                double modelRate = m->dsp->GetExpectedSampleRate();
                if (modelRate <= 0.0) modelRate = 48000.0;
                if (std::abs (modelRate - sr) > 1.0)
                {
                    m->resampler = std::make_unique<dsp::ResamplingContainer<float, 1, 12>> (modelRate);
                    m->resampler->Reset (sr, bs);
                    m->latency = m->resampler->GetLatency();
                    const int inner = (int) std::ceil (bs * modelRate / sr) + 16;
                    m->dsp->Reset (modelRate, inner);
                }
                else m->dsp->Reset (modelRate, bs);
                m->dsp->prewarm();
                // target loudness: a hard-picked note should come out around -18 dBFS
                m->normGain = juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 24.0f, -18.0f - outDb));
                m->cabIncluded = cab; m->id = id; m->name = name;
                const juce::ScopedLock sl (errLock); lastError.clear();
            }
            catch (const std::exception& e)
            {
                const juce::ScopedLock sl (errLock); lastError = juce::String ("Could not load ") + file.getFileName() + ": " + e.what();
                m.reset();
            }
            if (ticket != loadTicket.load()) return;    // a newer load was requested meanwhile
            if (m != nullptr) delete pending.exchange (m.release());
            loading.store (false);
        });
    }

    // also drops a load that is still running; a load() that follows takes the request back
    void clear() { ++loadTicket; loading.store (false); currentId.clear(); currentName.clear(); lastFile = juce::File(); lastCab = false; clearRequested.store (true); }

    // audio thread: process n mono samples in place. Returns false when no model is loaded.
    bool process (float* x, int n)
    {
        if (auto* p = pending.exchange (nullptr)) { auto* old = current; current = p; if (old) delete retired.exchange (old); }
        if (clearRequested.exchange (false)) { auto* old = current; current = nullptr; if (old) delete retired.exchange (old); }
        if (current == nullptr || n <= 0) return false;
        auto& m = *current;
        if (m.resampler)
        {
            float* in[1] = { x };
            float* out[1] = { scratch.data() };
            nam::DSP* d = m.dsp.get();
            m.resampler->ProcessBlock (in, out, n, [d] (float** i, float** o, int k) { d->process (i, o, k); });
            for (int s = 0; s < n; ++s) x[s] = scratch[(size_t) s] * m.normGain;
        }
        else
        {
            float* in = x; float* out = scratch.data();
            m.dsp->process (&in, &out, n);
            for (int s = 0; s < n; ++s) x[s] = scratch[(size_t) s] * m.normGain;
        }
        return true;
    }

    bool hasModel() const { return currentId.isNotEmpty(); }
    bool isLoading() const { return loading.load(); }
    bool cabIncluded() const { return lastCab; }
    juce::String getId() const { return currentId; }
    juce::String getName() const { return currentName; }
    int latency() const { return current != nullptr ? current->latency : 0; }
    juce::String error() const { const juce::ScopedLock sl (errLock); return lastError; }

private:
    void timerCallback() override { delete retired.exchange (nullptr); }

    juce::ThreadPool pool { 1 };
    std::atomic<Model*> pending { nullptr }, retired { nullptr };
    Model* current = nullptr;              // audio thread only
    std::atomic<bool> loading { false }, clearRequested { false };
    std::atomic<int> loadTicket { 0 };
    std::vector<float> scratch;
    double hostSr = 48000.0; int blockSize = 512;
    juce::File lastFile; juce::String currentId, currentName; float lastNormDb = -18.0f; bool lastCab = false;
    juce::CriticalSection errLock; juce::String lastError;
};

} // namespace va
