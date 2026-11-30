#include "DSP/LayerHost.h"
#include "DSP/Dsp.h"

namespace shiftr
{

LayerHost::LayerHost() = default;
LayerHost::~LayerHost() = default;

void LayerHost::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate;

    for (auto& l : layers)
    {
        for (int t = 1; t <= kNumModuleTypes; ++t)
            l.effects[(size_t) t].reset (createEffect ((ModuleType) t));

        for (auto& e : l.effects)
            if (e != nullptr)
                e->prepare (sr, juce::jmax (64, maxBlock));
    }

    reset();
}

void LayerHost::reset()
{
    for (auto& l : layers)
    {
        for (auto& e : l.effects)
            if (e != nullptr)
                e->reset();
        std::fill (l.wetL.begin(), l.wetL.end(), 0.0f);
        std::fill (l.wetR.begin(), l.wetR.end(), 0.0f);
        l.mixSmooth = -1.0f;
    }
}

void LayerHost::process (juce::AudioBuffer<float>& buffer, int numSamples,
                         LayerSnapshot* snaps, const float* laneOut, int laneStride)
{
    constexpr int kSub = 32;

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int start = 0; start < numSamples; start += kSub)
    {
        const int len = juce::jmin (kSub, numSamples - start);

        for (int li = 0; li < kNumLayers; ++li)
        {
            auto& s = snaps[li];
            if (! s.enabled || s.type <= 0 || s.type > kNumModuleTypes)
                continue;

            auto& slot = layers[(size_t) li];
            auto& fx = slot.effects[(size_t) s.type];
            if (fx == nullptr)
                continue;

            // ---- resolve modulation for this sub-block ----
            std::fill (s.mod.begin(), s.mod.end(), 0.0f);

            for (int k = 0; k < kModSlots; ++k)
            {
                if (! s.slotOn[(size_t) k] || s.dst[(size_t) k] < 0)
                    continue;

                const int src = juce::jlimit (0, kNumSources - 1, s.src[(size_t) k]);
                const int dst = juce::jlimit (0, kParamsPerModule - 1, s.dst[(size_t) k]);
                const float v = laneOut[(size_t) src * (size_t) laneStride + (size_t) start];
                s.mod[(size_t) dst] += v * s.depth[(size_t) k];
            }

            // clamp each destination to a sane -1..1 range
            for (auto& mv : s.mod)
                mv = juce::jlimit (-1.0f, 1.0f, mv);

            // ---- dry copy ----
            std::copy (L + start, L + start + len, slot.wetL.begin());
            if (R != nullptr)
                std::copy (R + start, R + start + len, slot.wetR.begin());
            else
                std::copy (L + start, L + start + len, slot.wetR.begin());

            // ---- process ----
            fx->process (slot.wetL.data(), slot.wetR.data(), len, s);

            // ---- mix / gain / pan ----
            const float mixTarget = juce::jlimit (0.0f, 1.0f, s.mix / 100.0f);

            if (slot.mixSmooth < 0.0f || std::abs (mixTarget - slot.mixSmooth) > 0.25f)
                slot.mixSmooth = mixTarget;      // first block / preset jump: no glide
            else
                slot.mixSmooth += (mixTarget - slot.mixSmooth) * 0.25f;

            const float m = slot.mixSmooth;
            const float gain = dbToGain (s.gainDb);
            const float phase = s.phaseInvert ? -1.0f : 1.0f;

            const float pan = juce::jlimit (-1.0f, 1.0f, s.pan / 100.0f);
            const float gl = std::cos ((pan * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi) * 1.41421356f;
            const float gr = std::sin ((pan * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi) * 1.41421356f;

            for (int i = 0; i < len; ++i)
            {
                const float dL = L[start + i];
                const float dR = (R != nullptr ? R[start + i] : dL);
                const float wL = slot.wetL[(size_t) i] * gl * gain * phase;
                const float wR = slot.wetR[(size_t) i] * gr * gain * phase;

                L[start + i] = dL * (1.0f - m) + wL * m;
                if (R != nullptr)
                    R[start + i] = dR * (1.0f - m) + wR * m;
            }
        }
    }
}

} // namespace shiftr
