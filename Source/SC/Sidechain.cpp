#include "SC/Sidechain.h"

namespace shiftr
{

void Sidechain::prepare (double sampleRate)
{
    sr = sampleRate;
    reset();
}

void Sidechain::reset()
{
    hp.reset(); split200.reset(); split3000.reset();
    env.fill (0.0f);
    armed = true;
    refractoryCounter = 0;
    fastEnv = slowEnv = 0.0f;
}

int Sidechain::process (const float* left, const float* right, int n,
                        const SidechainParams& p, float* envOut)
{
    const float inGain = dbToGain (p.inputGain + p.sensitivity);
    const float thr = dbToGain (p.threshold);
    const float rearmThr = thr * dbToGain (-juce::jmax (0.5f, p.hysteresis));

    attackCoef = 1.0f - std::exp (-1.0f / juce::jmax (1.0f, p.attack * 0.001f * (float) sr));
    const double rel = 1.0 - std::exp (-1.0 / juce::jmax (1.0, (double) p.release * 0.001 * sr));

    hp.set (p.hpFreq, 0.707f, sr);
    split200.set (200.0f, 0.707f, sr);
    split3000.set (3000.0f, 0.707f, sr);

    const int hpStages = (p.hpSlope == 0 ? 1 : (p.hpSlope == 1 ? 2 : 4));
    const float bandGain[3] = { dbToGain (p.lowGain), dbToGain (p.midGain), dbToGain (p.highGain) };

    const float refSamples = p.refractory * 0.001f * (float) sr;
    int triggered = -1;

    const float fastCoef = 1.0f - std::exp (-1.0f / juce::jmax (1.0f, 0.001f * (float) sr));
    const float slowCoef = 1.0f - std::exp (-1.0f / juce::jmax (1.0f, 0.05f * (float) sr));

    for (int i = 0; i < n; ++i)
    {
        float mono = 0.5f * (left[i] + (right != nullptr ? right[i] : left[i]));
        mono *= inGain;

        float x = mono;
        for (int s = 0; s < hpStages; ++s)
            x = hp.process (x).hp;

        const auto o200 = split200.process (x);
        const auto o3000 = split3000.process (o200.hp);

        const float low  = o200.lp * bandGain[0];
        const float mid  = o3000.lp * bandGain[1];
        const float high = o3000.hp * bandGain[2];

        auto follow = [&] (float v, int idx) -> float
        {
            const float a = std::abs (v);
            float& e = env[(size_t) idx];
            if (a > e) e += (a - e) * attackCoef;
            else       e = (float) (e + (a - e) * (1.0 - rel));
            return e;
        };

        env[0] = follow (x, 0) * (p.highOn || p.midOn || p.lowOn ? 1.0f : 1.0f);
        const float eLow  = follow (low, 1);
        const float eMid  = follow (mid, 2);
        const float eHigh = follow (high, 3);

        if (envOut != nullptr)
        {
            envOut[0 * n + i] = env[0];
            envOut[1 * n + i] = eLow;
            envOut[2 * n + i] = eMid;
            envOut[3 * n + i] = eHigh;
        }

        if (triggered < 0 && refractoryCounter <= 0)
        {
            const int detBand = juce::jlimit (0, 3, p.band);
            const float detEnv = (detBand == 0 ? env[0]
                                : detBand == 1 ? eLow
                                : detBand == 2 ? eMid : eHigh);

            bool fire = false;

            switch (p.trigger)
            {
                case 0: // Peak
                    if (armed && detEnv > thr) { fire = true; armed = false; }
                    else if (! armed && detEnv < rearmThr) { armed = true; }
                    break;

                case 1: // Transient
                {
                    fastEnv += (detEnv - fastEnv) * fastCoef;
                    slowEnv += (detEnv - slowEnv) * slowCoef;
                    if (fastEnv - slowEnv > thr * 0.5f) { fire = true; fastEnv = slowEnv; }
                    break;
                }

                case 2: // Gate
                case 3: // Follow
                default:
                    break;
            }

            if (fire)
            {
                triggered = i;
                refractoryCounter = (int) refSamples;
                armed = false;
            }
        }

        if (refractoryCounter > 0)
            --refractoryCounter;

        if (p.trigger == 0 && ! armed && env[(size_t) juce::jlimit (0, 3, p.band)] < rearmThr)
            armed = true;
    }

    return triggered;
}

} // namespace shiftr
