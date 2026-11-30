#include "DSP/Effect.h"
#include "DSP/Dsp.h"
#include <juce_dsp/juce_dsp.h>

namespace shiftr
{
namespace
{

//==============================================================================
static inline const float* P (const LayerSnapshot& s, ModuleType t) { return s.base.data() + moduleOffset (t); }
static inline const float* M (const LayerSnapshot& s, ModuleType t) { return s.mod.data()  + moduleOffset (t); }

//==============================================================================
struct VolumeEffect : Effect
{
    double sr = 48000.0;
    float  gain = 1.0f;
    float  panL = 1.0f, panR = 1.0f;

    void prepare (double sampleRate, int) override { sr = sampleRate; reset(); }
    void reset() override { gain = 1.0f; panL = panR = 1.0f; }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Volume);
        const float* m = M (s, ModuleType::Volume);

        const int   mode     = (int) p[0];
        const float depth    = juce::jlimit (0.0f, 60.0f, p[1]);
        const float floorDb  = juce::jmax (-60.0f, p[2]);
        const int   curve    = (int) p[3];
        const float smoothMs = juce::jmax (0.5f, p[4]);
        const float panFol   = p[5] / 100.0f;

        float a = juce::jlimit (0.0f, 1.0f, m[1]);

        switch (curve)
        {
            case 0: break;
            case 1: a = a * a; break;
            case 2: a = a * a * (3.0f - 2.0f * a); break;
            case 3: a = std::sqrt (a); break;
            default: break;
        }

        float targetDb = 0.0f;
        switch (mode)
        {
            case 0: targetDb = -depth * a; break;                       // Duck
            case 1: targetDb = (a > 0.02f) ? 0.0f : -depth; break;      // Gate
            case 2: targetDb =  depth * a; break;                       // Expand
            default: targetDb = -depth; break;                          // Trim
        }
        targetDb = juce::jmax (targetDb, floorDb);

        const float target = dbToGain (targetDb);
        const float coef = 1.0f - std::exp (-1.0f / juce::jmax (1.0f, smoothMs * 0.001f * (float) sr));

        const float pl = juce::jlimit (-1.0f, 1.0f, (a * 2.0f - 1.0f) * panFol);

        for (int i = 0; i < n; ++i)
        {
            gain += (target - gain) * coef;

            if (panFol > 0.0f)
            {
                panL = std::cos ((pl * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi);
                panR = std::sin ((pl * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi);
            }
            else { panL = panR = 0.70710678f; }

            L[i] *= gain * (panFol > 0.0f ? panL * 1.41421356f : 1.0f);
            R[i] *= gain * (panFol > 0.0f ? panR * 1.41421356f : 1.0f);
        }
    }
};

//==============================================================================
struct FilterEffect : Effect
{
    struct Ch { std::array<SVF, 4> svf; };
    std::array<Ch, 2> ch;
    double sr = 48000.0;

    void prepare (double sampleRate, int) override { sr = sampleRate; reset(); }
    void reset() override { for (auto& c : ch) for (auto& f : c.svf) f.reset(); }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Filter);
        const float* m = M (s, ModuleType::Filter);

        const int   type  = (int) p[0];
        const int   slope = (int) p[1];
        const int   stages = (slope == 0 ? 1 : (slope == 1 ? 2 : 4));

        float fc = juce::jlimit (20.0f, 20000.0f, p[2]) * std::pow (2.0f, juce::jlimit (-1.2f, 1.2f, m[2]) * 6.0f);
        fc *= std::pow (2.0f, ((s.note - 60.0f) / 12.0f) * (p[5] / 100.0f));
        fc = juce::jlimit (20.0f, (float) (sr * 0.45), fc);

        const float resN = juce::jlimit (0.0f, 100.0f, p[3] + m[3] * 100.0f);
        const float q = 0.5f * std::pow (40.0f, resN / 100.0f);

        const float driveDb = juce::jlimit (0.0f, 24.0f, p[4] + m[4] * 24.0f);
        const float drive = dbToGain (driveDb);
        const float comp = 1.0f / std::sqrt (drive);

        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < stages; ++k)
                ch[(size_t) c].svf[(size_t) k].set (fc, q, sr);

        auto run = [&] (float* buf, int c)
        {
            for (int i = 0; i < n; ++i)
            {
                float x = buf[i] * drive;
                if (driveDb > 0.01f) x = fastTanh (x);

                for (int k = 0; k < stages; ++k)
                {
                    auto o = ch[(size_t) c].svf[(size_t) k].process (x);
                    switch (type)
                    {
                        case 0: x = o.lp; break;
                        case 1: x = o.hp; break;
                        case 2: x = o.bp; break;
                        case 3: x = o.notch; break;
                        default: x = o.peak; break;
                    }
                }
                buf[i] = x * comp;
            }
        };

        run (L, 0);
        run (R, 1);
    }
};

//==============================================================================
struct DistortionEffect : Effect
{
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    juce::AudioBuffer<float> tmp;
    double sr = 48000.0;
    int    maxBlk = 32;
    float  hold[2] { 0.0f, 0.0f };
    int    holdCount = 0;
    OnePole toneL, toneR;

    void prepare (double sampleRate, int maxBlock) override
    {
        sr = sampleRate;
        maxBlk = juce::jmax (32, maxBlock);
        os = std::make_unique<juce::dsp::Oversampling<float>> (
                2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os->initProcessing ((size_t) maxBlk);
        tmp.setSize (2, maxBlk);
        reset();
    }

    void reset() override
    {
        if (os) os->reset();
        hold[0] = hold[1] = 0.0f;
        holdCount = 0;
        toneL.reset(); toneR.reset();
    }

    static inline float shape (float x, int mode, float bias)
    {
        x += bias;
        switch (mode)
        {
            case 0: return fastTanh (x);
            case 1: return x > 0.0f ? fastTanh (x) : fastTanh (x * 0.7f);
            case 2: return juce::jlimit (-0.8f, 0.8f, x * 1.4f);
            case 3:
            {
                float y = x;
                for (int k = 0; k < 3; ++k)
                    y = std::abs (y) > 1.0f ? (y > 0.0f ? 2.0f - y : -2.0f - y) : y;
                return y;
            }
            case 4: return std::abs (x) * 0.8f + x * 0.2f;
            default: return x;
        }
    }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Distortion);
        const float* m = M (s, ModuleType::Distortion);

        const int   mode   = (int) p[0];
        const float drive  = dbToGain (juce::jlimit (0.0f, 48.0f, p[1] + m[1] * 48.0f));
        const float bias   = juce::jlimit (-1.0f, 1.0f, p[2] + m[2] * 0.5f);
        const float tone   = juce::jlimit (0.0f, 1.0f, (p[3] + m[3] * 100.0f) / 100.0f);
        const int   bits   = juce::jlimit (1, 16, (int) p[4]);
        const int   down   = juce::jlimit (1, 64, (int) p[5]);
        const float trim   = dbToGain (p[6]);

        const bool crushOnly = (mode == 5);
        const bool useOS = (! crushOnly) && (p[1] > 0.05f);

        toneL.setCutoff (800.0f, sr);
        toneR.setCutoff (800.0f, sr);

        auto crush = [&] (float* buf, int ch, int count)
        {
            const float levels = std::pow (2.0f, (float) (bits - 1));
            for (int i = 0; i < count; ++i)
            {
                float x = buf[i];
                if (down > 1)
                {
                    if (holdCount % down == 0) hold[ch] = x;
                    x = hold[ch];
                    if (ch == 1) holdCount = (holdCount + 1) % (down * 64);
                }
                if (bits < 16) x = std::round (x * levels) / levels;
                buf[i] = x;
            }
        };

        if (crushOnly)
        {
            crush (L, 0, n);
            crush (R, 1, n);
        }
        else if (useOS)
        {
            tmp.copyFrom (0, 0, L, n);
            tmp.copyFrom (1, 0, R, n);
            juce::dsp::AudioBlock<float> block (tmp);
            auto sub = block.getSubBlock (0, (size_t) n);
            auto up = os->processSamplesUp (sub);

            const auto num = (int) up.getNumSamples();
            auto* l = up.getChannelPointer (0);
            auto* r = up.getChannelPointer (1);

            for (int i = 0; i < num; ++i)
            {
                l[i] = shape (l[i] * drive, mode, bias);
                r[i] = shape (r[i] * drive, mode, bias);
            }

            os->processSamplesDown (sub);
            std::copy (tmp.getReadPointer (0), tmp.getReadPointer (0) + n, L);
            std::copy (tmp.getReadPointer (1), tmp.getReadPointer (1) + n, R);
        }
        else
        {
            for (int i = 0; i < n; ++i)
            {
                L[i] = shape (L[i] * drive, mode, bias);
                R[i] = shape (R[i] * drive, mode, bias);
            }
        }

        // tone tilt + output trim, DC-safe
        const float t = tone;
        for (int i = 0; i < n; ++i)
        {
            const float lpL = toneL.lp (L[i]);
            const float lpR = toneR.lp (R[i]);
            L[i] = (lpL + (L[i] - lpL) * t * 2.0f) * trim;
            R[i] = (lpR + (R[i] - lpR) * t * 2.0f) * trim;
        }
    }
};

//==============================================================================
struct PhaserEffect : Effect
{
    static constexpr int kMaxStages = 12;
    std::array<std::array<float, kMaxStages>, 2> x1 {}, y1 {};
    std::array<float, 2> fbState {};
    std::array<LFO, 2> lfo;
    double sr = 48000.0;

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        lfo[0].reset (0.0); lfo[1].reset (0.25);
        reset();
    }
    void reset() override
    {
        for (auto& a : x1) a.fill (0.0f);
        for (auto& a : y1) a.fill (0.0f);
        fbState.fill (0.0f);
    }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Phaser);
        const float* m = M (s, ModuleType::Phaser);

        static const int stageTable[5] = { 2, 4, 6, 8, 12 };
        const int stages = stageTable[(size_t) juce::jlimit (0, 4, (int) p[0])];

        const float center = juce::jlimit (100.0f, 8000.0f, p[1] * std::pow (2.0f, m[1] * 4.0f));
        const float depth  = juce::jlimit (0.0f, 1.0f, (p[2] + m[2] * 100.0f) / 100.0f) * 2.5f;
        const float fb     = juce::jlimit (-0.95f, 0.95f, (p[3] + m[3] * 95.0f) / 100.0f);
        const float rate   = juce::jlimit (0.01f, 20.0f, p[4] * std::pow (2.0f, m[4] * 4.0f));
        const float spread = p[5] / 360.0f;

        lfo[0].setRate (rate, sr);
        lfo[1].setRate (rate, sr);

        float modL = 0.0f, modR = 0.0f;
        if (n > 0)
        {
            modL = lfo[0].triangle();
            modR = lfo[1].triangle();
        }

        auto run = [&] (float* buf, int c, float mod)
        {
            const float fc = juce::jlimit (40.0f, (float) (sr * 0.45),
                                           center * std::pow (2.0f, mod * depth * 0.5f + spread * 0.0f));
            const float t = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
            const float a = (1.0f - t) / (1.0f + t);

            for (int i = 0; i < n; ++i)
            {
                float x = buf[i] + fbState[(size_t) c] * fb;

                for (int k = 0; k < stages; ++k)
                {
                    const float y = -a * x + x1[(size_t) c][(size_t) k] + a * y1[(size_t) c][(size_t) k];
                    x1[(size_t) c][(size_t) k] = x;
                    y1[(size_t) c][(size_t) k] = y;
                    x = y;
                }

                fbState[(size_t) c] = juce::jlimit (-2.0f, 2.0f, x);
                buf[i] = x;
            }
        };

        run (L, 0, modL);
        run (R, 1, modR);
    }
};

//==============================================================================
struct FlangerEffect : Effect
{
    std::array<DelayLine, 2> line;
    std::array<DelayLine, 2> dryLine;   // used only in through-zero mode
    std::array<LFO, 2> lfo;
    std::array<OnePole, 2> fbHp;
    std::array<float, 2> fbState {};
    double sr = 48000.0;

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        const int maxSamples = (int) (0.05 * sr) + 8;
        for (auto& d : line) d.prepare (maxSamples);
        for (auto& d : dryLine) d.prepare (maxSamples);
        lfo[0].reset (0.0); lfo[1].reset (0.25);
        reset();
    }
    void reset() override
    {
        for (auto& d : line) d.clear();
        for (auto& d : dryLine) d.clear();
        for (auto& h : fbHp) h.reset();
        fbState.fill (0.0f);
    }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Flanger);
        const float* m = M (s, ModuleType::Flanger);

        const float baseMs = juce::jlimit (0.05f, 20.0f, p[0] * std::pow (2.0f, m[0] * 2.0f));
        const float depth  = juce::jlimit (0.0f, 1.0f, (p[1] + m[1] * 100.0f) / 100.0f);
        const float fb     = juce::jlimit (-0.95f, 0.95f, (p[2] + m[2] * 95.0f) / 100.0f);
        const float rate   = juce::jlimit (0.01f, 10.0f, p[3] * std::pow (2.0f, m[3] * 4.0f));
        const float spread = p[4] / 360.0f;
        const bool  tz     = p[5] > 0.5f;

        lfo[0].setRate (rate, sr);
        lfo[1].setRate (rate, sr);
        fbHp[0].setCutoff (20.0f, sr);
        fbHp[1].setCutoff (20.0f, sr);

        const float modL = lfo[0].triangle();
        const float modR = lfo[1].triangle();

        const float baseSamp = baseMs * 0.001f * (float) sr;
        const float maxD = baseSamp * 1.9f + 4.0f;

        auto run = [&] (float* buf, int c, float mod)
        {
            const float d = juce::jmax (1.0f, baseSamp * (1.0f + depth * mod * 0.9f));
            const float dryD = juce::jmax (1.0f, maxD - d);
            const float sign = (d - dryD) >= 0.0f ? 1.0f : -1.0f;

            for (int i = 0; i < n; ++i)
            {
                const float x = buf[i];
                const float wet = line[(size_t) c].read (d);
                const float dry = dryLine[(size_t) c].read (dryD);

                const float fbSig = fbHp[(size_t) c].hp (fbState[(size_t) c]);
                line[(size_t) c].write (x + fbSig * fb);
                dryLine[(size_t) c].write (x);
                fbState[(size_t) c] = wet;

                // through-zero: the dry path is delayed so the relative delay
                // sweeps through 0, with the polarity flip that implies
                buf[i] = tz ? 0.5f * (wet + dry * sign) : wet;
            }
        };

        run (L, 0, modL);
        run (R, 1, modR);
    }
};

//==============================================================================
struct ChorusEffect : Effect
{
    std::array<DelayLine, 2> line;
    std::array<LFO, 2> lfo;
    double sr = 48000.0;

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        for (auto& d : line) d.prepare ((int) (0.06 * sr) + 8);
        lfo[0].reset (0.0); lfo[1].reset (0.25);
        reset();
    }
    void reset() override { for (auto& d : line) d.clear(); }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Chorus);
        const float* m = M (s, ModuleType::Chorus);

        const int   voices = juce::jlimit (1, 4, (int) p[0]);
        const float baseMs = juce::jlimit (5.0f, 40.0f, p[1] * std::pow (2.0f, m[1] * 1.5f));
        const float depth  = juce::jlimit (0.0f, 1.0f, (p[2] + m[2] * 100.0f) / 100.0f);
        const float rate   = juce::jlimit (0.01f, 8.0f, p[3] * std::pow (2.0f, m[3] * 4.0f));
        const float spread = p[4] / 360.0f;
        const float width  = juce::jlimit (0.0f, 2.0f, (p[5] + m[5] * 200.0f) / 100.0f);

        lfo[0].setRate (rate, sr);
        lfo[1].setRate (rate, sr);

        const float modL = lfo[0].sine();
        const float modR = lfo[1].sine();
        const float baseSamp = baseMs * 0.001f * (float) sr;

        for (int c = 0; c < 2; ++c)
        {
            float* buf = (c == 0 ? L : R);
            const float mod = (c == 0 ? modL : modR);
            const float ph = (c == 0 ? 0.0f : spread);

            for (int i = 0; i < n; ++i)
            {
                const float x = buf[i];
                line[(size_t) c].write (x);

                float wet = 0.0f;
                for (int v = 0; v < voices; ++v)
                {
                    const float vp = ph + (float) v / (float) voices;
                    const float l = std::sin (juce::MathConstants<float>::twoPi * (vp + mod * 0.15f));
                    const float d = juce::jmax (1.0f, baseSamp * (1.0f + depth * 0.12f * l));
                    wet += line[(size_t) c].read (d);
                }
                wet /= (float) voices;
                buf[i] = wet;
            }
        }

        if (width != 1.0f)
        {
            for (int i = 0; i < n; ++i)
            {
                const float mid = 0.5f * (L[i] + R[i]);
                const float side = 0.5f * (L[i] - R[i]) * width;
                L[i] = mid + side;
                R[i] = mid - side;
            }
        }
    }
};

//==============================================================================
struct DelayEffect : Effect
{
    std::array<DelayLine, 2> line;
    std::array<OnePole, 2> dampL, dampR, hpL, hpR;
    std::array<Allpass, 4> diff;
    std::array<LFO, 2> lfo;
    double sr = 48000.0;
    float  curDelay = 1000.0f;

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        for (auto& d : line) d.prepare ((int) (2.1 * sr) + 8);
        reset();
    }
    void reset() override
    {
        for (auto& d : line) d.clear();
        for (auto* g : { &dampL[0], &dampL[1], &dampR[0], &dampR[1], &hpL[0], &hpL[1], &hpR[0], &hpR[1] }) g->reset();
        for (auto& a : diff) a.reset();
        curDelay = 1000.0f;
    }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Delay);
        const float* m = M (s, ModuleType::Delay);

        static const double gridPPQ[13] = { 4, 2, 1, 0.5, 0.25, 0.125, 1.5, 0.75, 0.375, 2.0/3, 1.0/3, 1.0/6, 1.0/12 };

        float delaySamples;
        if (p[0] > 0.5f)
        {
            const int div = juce::jlimit (0, 12, (int) p[1]);
            const double ppq = gridPPQ[(size_t) div];
            delaySamples = (float) (ppq * 60.0 / juce::jmax (20.0, s.bpm) * sr);
        }
        else
        {
            delaySamples = juce::jlimit (1.0f, 2000.0f, p[2] * std::pow (2.0f, m[2] * 2.0f)) * 0.001f * (float) sr;
        }
        delaySamples = juce::jlimit (8.0f, (float) (2.0 * sr), delaySamples);

        const float fb = juce::jlimit (0.0f, 0.95f, (p[3] + m[3] * 95.0f) / 100.0f);
        const float pp = juce::jlimit (0.0f, 1.0f, (p[4] + m[4] * 100.0f) / 100.0f);
        dampL[0].setCutoff (p[6], sr); dampR[0].setCutoff (p[6], sr);
        hpL[0].setCutoff (p[5], sr);  hpR[0].setCutoff (p[5], sr);

        const float modDepth = juce::jlimit (0.0f, 1.0f, p[8] / 100.0f) * 3.0f * 0.001f * (float) sr;
        lfo[0].setRate (p[9], sr); lfo[1].setRate (p[9], sr);
        const float modL = lfo[0].sine() * modDepth;
        const float modR = lfo[1].sine() * modDepth;

        // one-pole glide of the delay time to avoid clicks on division change
        curDelay += (delaySamples - curDelay) * 0.002f;

        const float diffAmt = juce::jlimit (0.0f, 0.8f, p[7] / 100.0f * 0.8f);
        for (auto& a : diff) a.set (diffAmt);

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];

            float dL = curDelay + modL;
            float dR = curDelay + modR;

            float wetL = line[0].read (dL);
            float wetR = line[1].read (dR);

            wetL = dampL[0].lp (wetL); wetL = hpL[0].hp (wetL);
            wetR = dampR[0].lp (wetR); wetR = hpR[0].hp (wetR);

            if (diffAmt > 0.001f)
            {
                wetL = diff[0].process (wetL); wetL = diff[1].process (wetL);
                wetR = diff[2].process (wetR); wetR = diff[3].process (wetR);
            }

            float toL = inL + wetL * fb * (1.0f - pp) + wetR * fb * pp;
            float toR = inR + wetR * fb * (1.0f - pp) + wetL * fb * pp;

            line[0].write (juce::jlimit (-4.0f, 4.0f, toL));
            line[1].write (juce::jlimit (-4.0f, 4.0f, toR));

            L[i] = wetL;
            R[i] = wetR;
        }
    }
};

//==============================================================================
struct ReverbEffect : Effect
{
    static constexpr int N = 8;
    std::array<DelayLine, N> line;
    std::array<OnePole, N> damp;
    std::array<Allpass, 2> diff;
    DelayLine pre;
    OnePole lowCut;
    OnePole highCut;
    std::array<float, N> lenSamples {};
    std::array<float, N> fbGain {};
    double sr = 48000.0;
    Rng rng;

    static constexpr float kLineMs[N] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.1f, 73.3f };

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        for (int i = 0; i < N; ++i)
            line[(size_t) i].prepare ((int) (0.25 * sr) + 16);
        pre.prepare ((int) (0.25 * sr) + 16);
        rng.seed (0x51F7u);
        reset();
    }

    void reset() override
    {
        for (auto& l : line) l.clear();
        for (auto& d : damp) d.reset();
        for (auto& d : diff) d.reset();
        pre.clear();
        lowCut.reset(); highCut.reset();
    }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Reverb);
        const float* m = M (s, ModuleType::Reverb);

        const float size   = juce::jlimit (0.1f, 2.0f, 0.35f + (p[1] + m[1] * 100.0f) / 100.0f * 1.3f);
        const float rt60   = juce::jlimit (0.2f, 20.0f, p[2] * std::pow (2.0f, m[2] * 3.0f));
        const float preMs  = juce::jlimit (0.0f, 200.0f, p[3]);
        const float dampN  = juce::jlimit (0.0f, 1.0f, (p[4] + m[4] * 100.0f) / 100.0f);
        const float diffN  = juce::jlimit (0.0f, 0.8f, p[5] / 100.0f * 0.8f);
        const float width  = juce::jlimit (0.0f, 2.0f, p[8] / 100.0f);

        for (int i = 0; i < N; ++i)
        {
            lenSamples[(size_t) i] = kLineMs[i] * size * 0.001f * (float) sr;
            const float lenSec = lenSamples[(size_t) i] / (float) sr;
            fbGain[(size_t) i] = juce::jlimit (0.0f, 0.9995f, std::pow (0.001f, lenSec / rt60));
            damp[(size_t) i].setCutoff (juce::jmap (dampN, 18000.0f, 700.0f), sr);
        }

        for (auto& d : diff) d.set (diffN);
        lowCut.setCutoff (p[6], sr);
        highCut.setCutoff (p[7], sr);

        const float preSamples = juce::jmax (1.0f, preMs * 0.001f * (float) sr);

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            pre.write (0.5f * (inL + inR));
            float x = pre.read (preSamples);
            x = diff[0].process (x);
            x = diff[1].process (x);

            std::array<float, N> v {};
            for (int k = 0; k < N; ++k)
                v[(size_t) k] = line[(size_t) k].read (lenSamples[(size_t) k]) * fbGain[(size_t) k];

            for (int k = 0; k < N; ++k)
                v[(size_t) k] = damp[(size_t) k].lp (v[(size_t) k]);

            // input injection (alternating polarity, keeps the network lively)
            for (int k = 0; k < N; ++k)
                v[(size_t) k] += x * ((k & 1) ? -0.28f : 0.28f);

            // normalised 8-point Hadamard
            for (int step = 1; step < N; step <<= 1)
                for (int a = 0; a < N; a += step << 1)
                    for (int b = a; b < a + step; ++b)
                    {
                        const float u = v[(size_t) b], w = v[(size_t) (b + step)];
                        v[(size_t) b] = u + w;
                        v[(size_t) (b + step)] = u - w;
                    }
            for (int k = 0; k < N; ++k)
                v[(size_t) k] *= 0.35355339f;

            for (int k = 0; k < N; ++k)
                line[(size_t) k].write (juce::jlimit (-4.0f, 4.0f, v[(size_t) k]));

            float outL = 0.25f * (v[0] + v[2] + v[4] + v[6]);
            float outR = 0.25f * (v[1] + v[3] + v[5] + v[7]);

            outL = highCut.lp (lowCut.hp (outL));
            outR = highCut.lp (lowCut.hp (outR));

            const float mid = 0.5f * (outL + outR);
            const float side = 0.5f * (outL - outR) * width;

            L[i] = mid + side;
            R[i] = mid - side;
        }
    }
};

//==============================================================================
struct ResonatorEffect : Effect
{
    static constexpr int kVoices = 8;
    std::array<std::array<SVF, kVoices>, 2> svf;
    double sr = 48000.0;

    void prepare (double sampleRate, int) override { sr = sampleRate; reset(); }
    void reset() override { for (auto& c : svf) for (auto& f : c) f.reset(); }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Resonator);
        const float* m = M (s, ModuleType::Resonator);

        const int   root = juce::jlimit (0, 127, (int) p[0] + (int) std::round (m[0] * 12.0f));
        const int   chord = (int) p[1];
        const int   voices = juce::jlimit (1, kVoices, (int) p[2]);
        const float decayMs = juce::jlimit (10.0f, 2000.0f, p[3] * std::pow (2.0f, m[3] * 2.0f));
        const float bright = juce::jlimit (0.0f, 1.0f, p[4] / 100.0f);
        const float inharm = juce::jlimit (0.0f, 0.15f, p[5] / 100.0f * 0.15f);
        const float spread = p[6] / 100.0f;

        static const float chords[7][8] = {
            { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f },
            { 1.0f, 1.5f, 1.5f, 1.5f, 1.5f, 1.5f, 1.5f, 1.5f },
            { 1.0f, 2.0f, 1.0f, 2.0f, 1.0f, 2.0f, 1.0f, 2.0f },
            { 1.0f, 1.5f, 2.0f, 1.0f, 1.5f, 2.0f, 1.0f, 1.5f },
            { 1.0f, 1.1892f, 1.4983f, 1.7818f, 2.0f, 2.3784f, 2.9970f, 3.5636f },
            { 1.0f, 1.2599f, 1.4983f, 1.8877f, 2.0f, 2.5198f, 2.9970f, 3.7754f },
            { 1.0f, 1.2f, 1.5f, 1.8f, 2.2f, 2.6f, 3.1f, 3.7f },
        };

        const float baseHz = 440.0f * std::pow (2.0f, ((float) root - 69.0f) / 12.0f);
        const float q = juce::jlimit (2.0f, 400.0f,
                                      juce::MathConstants<float>::pi * baseHz * decayMs * 0.001f);

        for (int v = 0; v < voices; ++v)
        {
            for (int c = 0; c < 2; ++c)
            {
                const float detune = 1.0f + inharm * ((float) v / (float) kVoices)
                                   + (c == 1 ? inharm * 0.5f : 0.0f);
                const float hz = juce::jlimit (20.0f, (float) (sr * 0.45),
                                               baseHz * chords[(size_t) chord][(size_t) v] * detune);
                svf[(size_t) c][(size_t) v].set (hz, q, sr);
            }
        }

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i] * (0.4f + bright * 0.6f);
            const float inR = R[i] * (0.4f + bright * 0.6f);

            float outL = 0.0f, outR = 0.0f;

            for (int v = 0; v < voices; ++v)
            {
                const float pan = spread * ((float) v / (float) juce::jmax (1, voices - 1) - 0.5f) * 2.0f;
                const float gl = std::cos ((pan * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi);
                const float gr = std::sin ((pan * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi);

                const float yl = svf[0][(size_t) v].process (inL).bp;
                const float yr = svf[1][(size_t) v].process (inR).bp;

                outL += yl * gl;
                outR += yr * gr;
            }

            const float g = 1.0f / std::sqrt ((float) voices);
            L[i] = outL * g;
            R[i] = outR * g;
        }
    }
};

//==============================================================================
struct ParticleEffect : Effect
{
    struct Grain
    {
        bool  active = false;
        float pos = 0.0f, len = 0.0f, age = 0.0f, inc = 1.0f;
        float panL = 0.7071f, panR = 0.7071f;
        bool  reverse = false;
        int   win = 0;
    };

    static constexpr int kMaxGrains = 32;
    std::array<Grain, kMaxGrains> grains;
    std::vector<float> bufL, bufR;
    int   size = 0, writePos = 0;
    float sched = 0.0f;
    Rng   rng;
    double sr = 48000.0;
    int    nextGrain = 0;

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        size = (int) (2.0 * sr);
        bufL.assign ((size_t) size, 0.0f);
        bufR.assign ((size_t) size, 0.0f);
        rng.seed (0xA51Fu);
        reset();
    }

    void reset() override
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        writePos = 0;
        sched = 0.0f;
        for (auto& g : grains) g.active = false;
        nextGrain = 0;
    }

    static inline float window (int w, float x)   // x in 0..1
    {
        switch (w)
        {
            case 1: { const float t = juce::jlimit (0.0f, 1.0f, juce::jmin (x, 1.0f - x) * 4.0f); return t; }
            case 2: return std::pow (1.0f - x, 1.5f);
            default: return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * x);
        }
    }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Particle);
        const float* m = M (s, ModuleType::Particle);

        const float sizeMs   = juce::jlimit (5.0f, 500.0f, p[0] * std::pow (2.0f, m[0] * 2.0f));
        const float density  = juce::jlimit (1.0f, 100.0f, p[1] * std::pow (2.0f, m[1] * 2.0f));
        const float pitch    = juce::jlimit (-24.0f, 24.0f, p[2] + m[2] * 24.0f);
        const float spray    = juce::jlimit (0.0f, 1.0f, p[3] / 100.0f);
        const float jitter   = juce::jlimit (0.0f, 1.0f, p[4] / 100.0f);
        const float revProb  = juce::jlimit (0.0f, 1.0f, p[5] / 100.0f);
        const int   win      = juce::jlimit (0, 2, (int) p[6]);
        const float feedback = juce::jlimit (0.0f, 0.9f, p[7] / 100.0f);

        const float grainLen = sizeMs * 0.001f * (float) sr;
        const float ratio    = std::pow (2.0f, pitch / 12.0f);
        const float spawnInc = density / (float) sr;

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];

            bufL[(size_t) writePos] = juce::jlimit (-4.0f, 4.0f, inL);
            bufR[(size_t) writePos] = juce::jlimit (-4.0f, 4.0f, inR);

            sched += spawnInc;
            while (sched >= 1.0f)
            {
                sched -= 1.0f;
                auto& g = grains[(size_t) nextGrain];
                nextGrain = (nextGrain + 1) % kMaxGrains;

                const float jit = 1.0f + jitter * rng.bipolar() * 0.5f;
                g.active = true;
                g.len = grainLen * jit;
                g.age = 0.0f;
                g.inc = ratio * jit;
                g.reverse = rng.uni() < revProb;
                g.win = win;
                const float sp = spray * rng.uni();
                g.pos = (float) writePos - sp * (float) size;
                while (g.pos < 0.0f) g.pos += (float) size;

                const float pan = rng.bipolar() * 0.6f;
                g.panL = std::cos ((pan * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi);
                g.panR = std::sin ((pan * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi);
            }

            float outL = 0.0f, outR = 0.0f;
            int activeCount = 0;

            for (auto& g : grains)
            {
                if (! g.active)
                    continue;

                const float x = g.age / juce::jmax (1.0f, g.len);
                if (x >= 1.0f)
                {
                    g.active = false;
                    continue;
                }

                int rp = (int) std::floor (g.pos);
                while (rp < 0) rp += size;
                rp %= size;
                const int rp2 = (rp + 1) % size;
                const float f = g.pos - std::floor (g.pos);
                const float sl = bufL[(size_t) rp] + (bufL[(size_t) rp2] - bufL[(size_t) rp]) * f;
                const float sr2 = bufR[(size_t) rp] + (bufR[(size_t) rp2] - bufR[(size_t) rp]) * f;

                const float w = window (g.win, x);
                outL += sl * w * g.panL;
                outR += sr2 * w * g.panR;
                ++activeCount;

                const float dir = g.reverse ? -1.0f : 1.0f;
                g.pos += g.inc * dir;
                while (g.pos < 0.0f) g.pos += (float) size;
                while (g.pos >= (float) size) g.pos -= (float) size;
                g.age += 1.0f;
            }

            const float norm = activeCount > 0 ? 1.0f / std::sqrt ((float) activeCount) : 1.0f;
            L[i] = outL * norm;
            R[i] = outR * norm;

            if (feedback > 0.001f)
            {
                bufL[(size_t) writePos] += L[i] * feedback;
                bufR[(size_t) writePos] += R[i] * feedback;
            }

            if (++writePos >= size) writePos = 0;
        }
    }
};

//==============================================================================
struct PitchEffect : Effect
{
    DelayLine line;
    double sr = 48000.0;
    float phase = 0.0f;

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        line.prepare ((int) (0.25 * sr) + 8);
        reset();
    }
    void reset() override { line.clear(); phase = 0.0f; }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Pitch);
        const float* m = M (s, ModuleType::Pitch);

        const float semis = juce::jlimit (-24.0f, 24.0f, p[0] + m[0] * 24.0f);
        const float winMs = juce::jlimit (10.0f, 200.0f, p[1]);
        const float rate = std::pow (2.0f, semis / 12.0f);
        const float W = winMs * 0.001f * (float) sr;

        for (int i = 0; i < n; ++i)
        {
            line.write (L[i]);
            line.write (R[i]);
            // (single shared line is intentional: taps are channel-consistent)

            const float d1 = juce::jmax (1.0f, phase * W) * 2.0f;
            const float ph2 = std::fmod (phase + 0.5f, 1.0f);
            const float d2 = juce::jmax (1.0f, ph2 * W) * 2.0f;

            const float g1 = std::sin (juce::MathConstants<float>::pi * phase);
            const float g2 = std::cos (juce::MathConstants<float>::pi * phase);

            L[i] = line.read (d1) * g1 + line.read (d2) * g2;
            R[i] = line.read (d1 + 1.0f) * g1 + line.read (d2 + 1.0f) * g2;

            phase += (1.0f - rate) / W;
            if (phase >= 1.0f) phase -= std::floor (phase);
            if (phase < 0.0f)  phase += 1.0f;
        }

        // formant tilt (simple high-shelf compensation)
        const float formant = juce::jlimit (0.0f, 1.0f, p[2] / 100.0f);
        if (formant > 0.001f)
        {
            const float g = 1.0f + formant * (rate > 1.0f ? 0.6f : -0.4f);
            for (int i = 0; i < n; ++i) { L[i] *= g; R[i] *= g; }
        }
    }
};

//==============================================================================
struct PanEffect : Effect
{
    double sr = 48000.0;
    float gl = 0.7071f, gr = 0.7071f;

    void prepare (double sampleRate, int) override { sr = sampleRate; reset(); }
    void reset() override { gl = gr = 0.7071f; }

    void process (float* L, float* R, int n, const LayerSnapshot& s) override
    {
        const float* p = P (s, ModuleType::Pan);
        const float* m = M (s, ModuleType::Pan);

        float pos = juce::jlimit (-1.0f, 1.0f, (p[0] + m[0] * 100.0f) / 100.0f);
        const float depth = juce::jlimit (0.0f, 1.0f, p[1] / 100.0f);
        const bool  linear = p[2] < 0.5f;
        const bool  invert = p[3] > 0.5f;

        pos *= depth;
        if (invert) pos = -pos;

        const float t = (pos * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi;
        const float tl = linear ? (1.0f - pos) * 0.5f : std::cos (t) * 1.41421356f;
        const float tr = linear ? (1.0f + pos) * 0.5f : std::sin (t) * 1.41421356f;

        const float coef = 1.0f - std::exp (-1.0f / (0.005f * (float) sr));

        for (int i = 0; i < n; ++i)
        {
            gl += (tl - gl) * coef;
            gr += (tr - gr) * coef;
            L[i] *= gl;
            R[i] *= gr;
        }
    }
};

} // namespace

//==============================================================================
Effect* createEffect (ModuleType type)
{
    switch (type)
    {
        case ModuleType::Volume:     return new VolumeEffect();
        case ModuleType::Filter:     return new FilterEffect();
        case ModuleType::Distortion: return new DistortionEffect();
        case ModuleType::Phaser:     return new PhaserEffect();
        case ModuleType::Flanger:    return new FlangerEffect();
        case ModuleType::Chorus:     return new ChorusEffect();
        case ModuleType::Delay:      return new DelayEffect();
        case ModuleType::Reverb:     return new ReverbEffect();
        case ModuleType::Resonator:  return new ResonatorEffect();
        case ModuleType::Particle:   return new ParticleEffect();
        case ModuleType::Pitch:      return new PitchEffect();
        case ModuleType::Pan:        return new PanEffect();
        case ModuleType::Empty:
        default:                     return nullptr;
    }
}

} // namespace shiftr
