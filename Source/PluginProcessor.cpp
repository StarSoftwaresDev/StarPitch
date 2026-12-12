// StarPitch - Rubber Band R3 Finer engine, M/S Adaptive stereo.
// Rubber Band is GPL. Personal testing only until a commercial licence is bought.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <rubberband/RubberBandStretcher.h>
#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>
#include "BinaryData.h"

namespace
{
    // Fixed M/S Adaptive settings.
    constexpr float kSideLevel = 1.00f;

    struct Fifo
    {
        std::vector<float> d[2];
        size_t cap = 0, mask = 0, r = 0, count = 0;
        int nch = 2;

        void init(size_t minCap, int channels)
        {
            nch = channels;
            cap = 1;
            while (cap < minCap) cap <<= 1;
            mask = cap - 1;
            d[0].assign(cap, 0.f);
            d[1].assign(cap, 0.f);
            r = 0;
            count = 0;
        }
        void clear() { r = 0; count = 0; }
        void pushZeros(size_t n)
        {
            n = std::min(n, cap - count);
            for (int c = 0; c < nch; ++c)
                for (size_t i = 0; i < n; ++i) d[c][(r + count + i) & mask] = 0.f;
            count += n;
        }
        void push(const float* const* in, size_t n)
        {
            n = std::min(n, cap - count);
            for (int c = 0; c < nch; ++c)
                for (size_t i = 0; i < n; ++i) d[c][(r + count + i) & mask] = in[c][i];
            count += n;
        }
        size_t pop(float* const* out, size_t n)
        {
            n = std::min(n, count);
            for (int c = 0; c < nch; ++c)
                for (size_t i = 0; i < n; ++i) out[c][i] = d[c][(r + i) & mask];
            r = (r + n) & mask;
            count -= n;
            return n;
        }
    };

    //==========================================================================
    // Streaming Rubber Band R3 real-time engine, 1 or 2 channels. Any block size in, same size out.
    class Stretcher
    {
    public:
        using RB = RubberBand::RubberBandStretcher;

        Stretcher(double sampleRate, int channels, int maxChunk) : sr(sampleRate), nch(channels)
        {
            const int opts = (int) RB::OptionProcessRealTime | (int) RB::OptionEngineFiner
                           | (int) RB::OptionPitchHighQuality | (int) RB::OptionChannelsTogether
                           | (int) RB::OptionWindowStandard;
            rb = std::make_unique<RB>((size_t) sr, (size_t) nch, opts, 1.0, 1.0);
            rb->setMaxProcessSize((size_t) std::max(maxChunk, 1024));
            outF.init(1 << 17, nch);
            for (int c = 0; c < 2; ++c) tmp[c].assign(kTmp, 0.f);
            reserve = 2048;
            reset();
        }

        void setRatio(double ratio)
        {
            if (ratio != lastRatio) { rb->setPitchScale(ratio); lastRatio = ratio; }
        }

        void process(const float* const* in, float* const* out, int n)
        {
            rb->process(in, (size_t) n, false);
            float* t[2] = { tmp[0].data(), tmp[1].data() };
            for (;;)
            {
                const int avail = rb->available();
                if (avail <= 0) break;
                const size_t got = rb->retrieve(t, (size_t) std::min(avail, (int) kTmp));
                if (got == 0) break;
                outF.push(t, got);
            }
            const size_t got = outF.pop(out, (size_t) n);
            if ((int) got < n)
            {
                for (int c = 0; c < nch; ++c) std::fill(out[c] + got, out[c] + n, 0.f);
                underflows.fetch_add(1);
            }
        }

        void reset()
        {
            rb->reset();
            outF.clear();
            outF.pushZeros((size_t) reserve);
        }

        void setReserve(int r) { reserve = r; reset(); }

        // Smallest FIFO reserve that never underflows on noise at +12, -12 and 0.
        int calibrate(int chunk)
        {
            const int R0 = 16384;
            chunk = juce::jlimit(32, 2048, chunk);
            std::vector<float> x0((size_t) chunk), x1((size_t) chunk), y0((size_t) chunk), y1((size_t) chunk);
            std::uint32_t seed = 12345u;
            int slack = R0;
            const double ratios[3] = { 2.0, 0.5, 1.0 };
            for (double ratio : ratios)
            {
                reserve = R0;
                reset();
                setRatio(ratio);
                const int total = (int) (sr * 0.8);
                for (int pos = 0; pos < total; pos += chunk)
                {
                    const int n = std::min(chunk, total - pos);
                    for (int i = 0; i < n; ++i)
                    {
                        seed = seed * 1664525u + 1013904223u;
                        const float v = ((float) (seed >> 9) * (1.f / 8388608.f) - 1.f) * 0.1f;
                        x0[(size_t) i] = v;
                        x1[(size_t) i] = v * 0.8f;
                    }
                    const float* in[2] = { x0.data(), x1.data() };
                    float* out[2] = { y0.data(), y1.data() };
                    process(in, out, n);
                    slack = std::min(slack, (int) outF.count);
                }
            }
            reserve = juce::jlimit(256, R0, R0 - slack + 512);
            setRatio(1.0);
            reset();
            underflows.store(0);
            return reserve;
        }

        // Impulse test through the real streaming path.
        int measureLatency()
        {
            const int total = (int) (sr * 1.5), blk = 256;
            std::vector<float> x0((size_t) blk), x1((size_t) blk), y0((size_t) blk), y1((size_t) blk);
            float best = 0.f;
            int bestIdx = -1, pos = 0;
            setRatio(1.0);
            reset();
            while (pos < total)
            {
                const int n = std::min(blk, total - pos);
                std::fill(x0.begin(), x0.end(), 0.f);
                std::fill(x1.begin(), x1.end(), 0.f);
                if (pos == 0) { x0[0] = 1.f; x1[0] = 1.f; }
                const float* in[2] = { x0.data(), x1.data() };
                float* out[2] = { y0.data(), y1.data() };
                process(in, out, n);
                for (int i = 0; i < n; ++i)
                {
                    const float a = std::abs(y0[(size_t) i]);
                    if (a > best) { best = a; bestIdx = pos + i; }
                }
                pos += n;
            }
            reset();
            underflows.store(0);
            return (bestIdx >= 0 && best > 1.0e-4f) ? bestIdx : reserve + (int) rb->getStartDelay();
        }

        std::atomic<int> underflows { 0 };

    private:
        static constexpr size_t kTmp = 4096;
        double sr;
        int nch;
        std::unique_ptr<RB> rb;
        Fifo outF;
        std::vector<float> tmp[2];
        int reserve = 2048;
        double lastRatio = 1.0;
    };
}

//==============================================================================
class StarPitch : public juce::AudioProcessor
{
public:
    StarPitch()
        : AudioProcessor(BusesProperties()
              .withInput("Input", juce::AudioChannelSet::stereo(), true)
              .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          apvts(*this, nullptr, "STATE", layout())
    {
        semis = apvts.getRawParameterValue("semitones");
    }

    juce::AudioProcessorValueTreeState& getApvts() { return apvts; }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout l;
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{"semitones", 1}, "Semitones",
              NormalisableRange<float>(-12.f, 12.f, 1.f), 0.f));
        return l;
    }

    //==============================================================================
    void prepareToPlay(double sampleRate, int samplesPerBlock) override
    {
        std::unique_ptr<Stretcher> oldM, oldS;
        {
            const juce::SpinLock::ScopedLockType lock(engineLock);
            sr = sampleRate;
            maxChunk = std::max(1, samplesPerBlock);
            for (auto* v : { &bm, &bs, &bom, &bos })
                v->assign((size_t) maxChunk, 0.f);
            // Old engines were built for the previous rate/block size; never run them
            // against the new scratch buffers. Output is silent until reconfigure() swaps.
            oldM = std::move(engM); oldS = std::move(engS);
            adaptG = 1.f; eM = eS = 0.f;
        }
        oldM.reset(); oldS.reset();   // free outside the audio lock
        reconfigure();
        setLatencySamples(reportedLatency.load());
    }

    void releaseResources() override {}

    void processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        const juce::SpinLock::ScopedTryLockType lock(engineLock);
        if (! lock.isLocked() || ! engM || ! engS || buf.getNumChannels() < 2)
        {
            buf.clear();
            return;
        }
        const int total = buf.getNumSamples();
        const double ratio = std::pow(2.0, (double) semis->load() / 12.0);
        for (auto* e : { engM.get(), engS.get() })
            if (e) e->setRatio(ratio);

        for (int s = 0; s < total; s += maxChunk)
            processChunk(buf, s, std::min(maxChunk, total - s));

        int u = 0;
        for (auto* e : { engM.get(), engS.get() })
            if (e) u += e->underflows.load();
        underflowTotal.store(u);
    }

    bool isBusesLayoutSupported(const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "StarPitch"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& d) override
    {
        if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, d);
    }
    void setStateInformation(const void* d, int s) override
    {
        if (auto xml = getXmlFromBinary(d, s)) apvts.replaceState(juce::ValueTree::fromXml(*xml));
    }

    int getReportedLatency() const { return reportedLatency.load(); }
    int getMismatch() const { return mismatch.load(); }
    int getUnderflows() const { return underflowTotal.load(); }

private:
    // Message thread: build, calibrate, measure outside the audio lock, then swap.
    void reconfigure()
    {
        if (sr <= 0.0) return;

        std::unique_ptr<Stretcher> m, s;
        m = std::make_unique<Stretcher>(sr, 1, maxChunk);
        s = std::make_unique<Stretcher>(sr, 1, maxChunk);

        Stretcher* first = m.get();
        const int res = first->calibrate(maxChunk);

        int lmax = 0, lmin = INT_MAX;
        for (auto* e : { m.get(), s.get() })
            if (e)
            {
                e->setReserve(res);
                const int L = e->measureLatency();
                lmax = std::max(lmax, L);
                lmin = std::min(lmin, L);
            }

        std::unique_ptr<Stretcher> om, os;
        {
            const juce::SpinLock::ScopedLockType lock(engineLock);
            om = std::move(engM); os = std::move(engS);
            engM = std::move(m); engS = std::move(s);
            adaptG = 1.f;
            eM = eS = 0.f;
            reportedLatency.store(lmax);
            mismatch.store(lmax - lmin);
            underflowTotal.store(0);
        }
    }

    float adaptiveTarget(const float* m, const float* s, int n)
    {
        double em = 0.0, es = 0.0;
        for (int i = 0; i < n; ++i) { em += (double) m[i] * m[i]; es += (double) s[i] * s[i]; }
        em /= n; es /= n;
        if (! std::isfinite(em) || ! std::isfinite(es)) { eM = eS = 0.f; return 1.f; }   // NaN/Inf input must not poison the smoother
        const float a = 1.f - std::exp(-(float) n / (0.1f * (float) sr));
        eM += a * ((float) em - eM);
        eS += a * ((float) es - eS);
        const float dB = 10.f * std::log10((eS + 1.0e-12f) / (eM + 1.0e-12f));
        return juce::jlimit(0.f, 1.f, (dB + 26.f) / 12.f);   // side below -26 dB re mid: dropped
    }

    void processChunk(juce::AudioBuffer<float>& buf, int start, int n)
    {
        float* d0 = buf.getWritePointer(0) + start;
        float* d1 = buf.getWritePointer(1) + start;
        const float side = kSideLevel;

        float* m = bm.data();   float* s = bs.data();
        float* om = bom.data(); float* os = bos.data();

        for (int i = 0; i < n; ++i)
        {
            m[i] = 0.5f * (d0[i] + d1[i]);
            s[i] = 0.5f * (d0[i] - d1[i]);
        }
        float g = 1.f;
        g = adaptiveTarget(m, s, n);
        const float g0 = adaptG;
        for (int i = 0; i < n; ++i)
            s[i] *= side * (g0 + (g - g0) * (float) (i + 1) / (float) n);
        adaptG = g;

        const float* mi[1] = { m };  float* mo[1] = { om };
        const float* si[1] = { s };  float* so[1] = { os };
        engM->process(mi, mo, n);
        engS->process(si, so, n);

        for (int i = 0; i < n; ++i)
        {
            d0[i] = om[i] + os[i];
            d1[i] = om[i] - os[i];
        }
    }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float>* semis{};

    juce::SpinLock engineLock;
    double sr = 0.0;
    int maxChunk = 512;
    std::unique_ptr<Stretcher> engM, engS;
    std::vector<float> bm, bs, bom, bos;
    float adaptG = 1.f, eM = 0.f, eS = 0.f;
    std::atomic<int> reportedLatency { 0 }, mismatch { 0 }, underflowTotal { 0 };
};

class StarPitchEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StarPitchEditor(StarPitch& p)
        : AudioProcessorEditor(&p), proc(p),
          web(juce::WebBrowserComponent::Options{}
                  .withNativeIntegrationEnabled()
                  .withResourceProvider([this](const juce::String& url) { return getResource(url); })
                  .withEventListener("pitch", [this](const juce::var& v) { onPitch(v); }))
    {
        addAndMakeVisible(web);
        web.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
        setSize(480, 480);
        startTimerHz(20);
    }

    void resized() override { web.setBounds(getLocalBounds()); }

private:
    std::optional<juce::WebBrowserComponent::Resource> getResource(const juce::String& url)
    {
        if (url == "/" || url == "/index.html")
        {
            auto* d = reinterpret_cast<const std::byte*>(BinaryData::index_html);
            return juce::WebBrowserComponent::Resource{
                std::vector<std::byte>(d, d + BinaryData::index_htmlSize), juce::String("text/html")};
        }
        return std::nullopt;
    }

    void onPitch(const juce::var& v)
    {
        const float s = (float) (double) v.getProperty("value", 0.0);
        if (auto* p = proc.getApvts().getParameter("semitones"))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(s));
            p->endChangeGesture();
        }
        lastUserMs = juce::Time::getMillisecondCounter();
    }

    void timerCallback() override
    {
        if (juce::Time::getMillisecondCounter() - lastUserMs < 400) return;
        const int v = (int) std::round(proc.getApvts().getRawParameterValue("semitones")->load());
        web.evaluateJavascript("window.setPitch&&window.setPitch(" + juce::String(v) + ")");
    }

    StarPitch& proc;
    juce::WebBrowserComponent web;
    juce::uint32 lastUserMs = 0;
};

juce::AudioProcessorEditor* StarPitch::createEditor() { return new StarPitchEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StarPitch(); }
