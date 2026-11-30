#include "Mod/Sequencer.h"
#include <climits>

namespace shiftr
{

// 1/1, 1/2, 1/4, 1/8, 1/16, 1/32, dotted 1/4, 1/8, 1/16, triplet 1/4, 1/8, 1/16, 1/32
static const double kGridPPQ[13] = {
    4.0, 2.0, 1.0, 0.5, 0.25, 0.125,
    1.5, 0.75, 0.375,
    2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.0 / 12.0
};

double Sequencer::gridPPQ (int g) noexcept
{
    return kGridPPQ[(size_t) juce::jlimit (0, 12, g)];
}

static inline juce::uint32 nextRand (juce::uint32& s) noexcept
{
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

void Sequencer::resetAll()
{
    for (int i = 0; i < kNumLanes; ++i)
    {
        st[(size_t) i] = State {};
        st[(size_t) i].rng = 0x9E3779B9u * (juce::uint32) (i + 1);
    }
}

void Sequencer::retrigger (int lane, double ppq)
{
    if (lane < 0 || lane >= kNumLanes)
        return;
    auto& s = st[(size_t) lane];
    s.offset = ppq;
    s.lastIndex = LLONG_MIN;
    s.initialised = false;
}

// Pair-wise time warp: 0% straight, 100% triplet shuffle.
static inline double swingWarp (double raw, float swingPercent) noexcept
{
    const double s = (double) juce::jlimit (0.0f, 100.0f, swingPercent) / 100.0;
    if (s <= 1.0e-6)
        return raw;

    const double ratio = 0.5 + s * (2.0 / 3.0 - 0.5);
    const double pair = std::floor (raw / 2.0);
    const double inPair = raw - 2.0 * pair;

    if (inPair < 2.0 * ratio)
        return 2.0 * pair + inPair * (0.5 / ratio);

    return 2.0 * pair + 1.0 + (inPair - 2.0 * ratio) * (0.5 / (1.0 - ratio));
}

static inline int wrapIndex (long long idx, int steps) noexcept
{
    if (steps <= 0) return 0;
    long long m = idx % steps;
    if (m < 0) m += steps;
    return (int) m;
}

void Sequencer::render (const LaneSnapshot* lanes,
                        double hostPpq, double freePpq, double bpm,
                        const ShapeBank& bank,
                        float* out, int numSamples, int stride)
{
    const double ppqPerSample = bpm / (60.0 * sr);

    for (int i = 0; i < numSamples; ++i)
    {
        const double hPos = hostPpq + ppqPerSample * (double) i;
        const double fPos = freePpq + ppqPerSample * (double) i;

        for (int l = 0; l < kNumLanes; ++l)
        {
            auto& s = st[(size_t) l];
            const auto& p = lanes[(size_t) l];

            if (! p.enabled || p.steps <= 0)
            {
                s.smoothed += (0.0f - s.smoothed) * 0.01f;
                out[(size_t) l * (size_t) stride + (size_t) i] = s.smoothed;
                continue;
            }

            const double pos = (p.retrigger == 4 ? fPos : (hPos - s.offset));
            const double stepDur = Sequencer::gridPPQ (p.grid) / juce::jmax (0.01f, p.rate);
            const double raw = pos / stepDur + (double) p.phase / 360.0;
            const double warped = swingWarp (raw, p.swing);

            const long long idx = (long long) std::floor (warped);
            const double u = warped - (double) idx;

            const int count = juce::jlimit (1, kMaxSteps, p.steps);

            if (idx != s.lastIndex || ! s.initialised)
            {
                s.lastIndex = idx;
                s.initialised = true;

                int step = wrapIndex (idx, count);

                switch (p.direction)
                {
                    case 1: step = count - 1 - step; break;
                    case 2:
                    {
                        const int period = juce::jmax (1, 2 * (count - 1));
                        const int k = wrapIndex (idx, period);
                        step = (k <= count - 1) ? k : (period - k);
                        break;
                    }
                    case 3:
                        step = (int) (nextRand (s.rng) % (juce::uint32) count);
                        break;
                    default: break;
                }

                s.lastStep = step;
                s.lastCount = count;

                const float prob = p.stepProb[(size_t) step];
                s.fired = (nextRand (s.rng) % 10000u) < (juce::uint32) (prob * 100.0f);
            }

            const int step = juce::jlimit (0, count - 1, s.lastStep);
            const int flags = p.stepFlags[(size_t) step];
            float target = s.held;

            if ((flags & 1) != 0 && s.fired)
            {
                const int ratchet = juce::jlimit (1, 8, p.stepRatchet[(size_t) step]);
                const double ru = u * (double) ratchet;
                const float sub = (float) (ru - std::floor (ru));

                const int shapeIdx = juce::jlimit (0, kNumShapes - 1, p.stepShape[(size_t) step]);
                const float* lut = bank.lut (shapeIdx);
                float v = ShapeBank::sampleLut (lut, sub);
                v *= p.stepLevel[(size_t) step];
                target = v;
                s.held = v;
            }

            // smoothing (0 ms => instant)
            if (p.smooth <= 0.05f)
                s.smoothed = target;
            else
            {
                const float coef = 1.0f - std::exp (-1.0f / (float) (sr * 0.001 * (double) p.smooth));
                s.smoothed += (target - s.smoothed) * juce::jlimit (0.0f, 1.0f, coef);
            }

            float v = s.smoothed;
            if (p.polarity == 1)
                v = v * 2.0f - 1.0f;
            else
                v = juce::jlimit (0.0f, 1.0f, v);

            const float lvl = juce::jlimit (0.0f, 1.0f, p.level / 100.0f);
            out[(size_t) l * (size_t) stride + (size_t) i] = v * lvl;

            if (i == numSamples - 1)
                lastPhase[(size_t) l] = (float) u;
        }
    }

    for (int l = 0; l < kNumLanes; ++l)
    {
        lastStep[(size_t) l] = st[(size_t) l].lastStep;
        lastCount[(size_t) l] = st[(size_t) l].lastCount;
    }
}

} // namespace shiftr
