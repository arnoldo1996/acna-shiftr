#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>
#include <vector>
#include <cmath>

#include "Plugin/PluginProcessor.h"

using namespace shiftr;

static int failures = 0;

static void check (bool ok, const char* what, double detail = 0.0)
{
    std::printf ("%s  %s", ok ? "[ ok ]" : "[FAIL]", what);
    if (detail != 0.0) std::printf ("  (%.5f)", detail);
    std::printf ("\n");
    if (! ok) ++failures;
}

static void setParam (ShiftrProcessor& p, const juce::String& id, float value)
{
    if (auto* prm = p.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

static void render (ShiftrProcessor& p, juce::AudioBuffer<float>& buf, int blocks, float freq = 110.0f)
{
    juce::MidiBuffer midi;
    const int n = buf.getNumSamples();
    double phase = 0.0;
    const double inc = 2.0 * 3.14159265358979 * freq / 48000.0;

    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < n; ++i)
        {
            const float s = (float) std::sin (phase) * 0.7f;
            phase += inc;
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        p.processBlock (buf, midi);
    }
}

//==============================================================================
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::printf ("ACNA SHIFTR — processor integration tests\n");
    std::printf ("------------------------------------------\n");

    auto procPtr = std::make_unique<ShiftrProcessor>();
    auto& proc = *procPtr;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    // ---- parameter inventory ----
    check (proc.getParameters().size() == 882, "parameter count is 882",
           (double) proc.getParameters().size());

    juce::StringArray ids;
    for (auto* p : proc.getParameters())
        ids.add (p->getName (128));
    check (proc.getLatencySamples() == 0, "reported latency is zero",
           (double) proc.getLatencySamples());

    bool sidechainBus = false;
    for (int i = 0; i < proc.getBusCount (true); ++i)
        if (proc.getBus (true, i)->getName() == "Sidechain")
            sidechainBus = true;
    check (sidechainBus, "sidechain aux bus is declared");

    // ---- modulated volume actually ducks ----
    setParam (proc, "l1_type", 1.0f);        // Volume
    setParam (proc, "l1_vol_depth", 60.0f);
    setParam (proc, "l1_vol_smooth", 1.0f);
    setParam (proc, "slot1_1_depth", 100.0f);
    setParam (proc, "ml1_enabled", 1.0f);
    setParam (proc, "ml1_steps", 1.0f);
    setParam (proc, "ml1_smooth", 0.0f);
    setParam (proc, "ml1_grid", 2.0f);       // 1/4
    setParam (proc, "g_mix", 100.0f);

    proc.shared.slotSource[0][0].store (0);
    proc.shared.slotDest[0][0].store (1);
    proc.shared.slotEnabled[0][0].store (1);

    {
        juce::AudioBuffer<float> buf (2, 512);
        std::vector<float> levels;

        juce::MidiBuffer midi;
        double phase = 0.0;
        for (int b = 0; b < 80; ++b)   // ~0.85 s
        {
            for (int i = 0; i < 512; ++i)
            {
                const float s = (float) std::sin (phase) * 0.7f;
                phase += 2.0 * 3.14159265358979 * 110.0 / 48000.0;
                buf.setSample (0, i, s);
                buf.setSample (1, i, s);
            }
            proc.processBlock (buf, midi);
            levels.push_back (buf.getRMSLevel (0, 0, 512));
        }

        float lo = 1.0e9f, hi = 0.0f;
        for (size_t i = 10; i < levels.size(); ++i)
        {
            lo = juce::jmin (lo, levels[i]);
            hi = juce::jmax (hi, levels[i]);
        }

        check (hi > 0.2f && hi < 0.6f, "unmodulated passages pass audio at unity", hi);
        check (lo < 0.05f, "modulated passages duck to silence", lo);
        check (hi / juce::jmax (1.0e-6f, lo) > 10.0f, "ducking depth exceeds 20 dB", hi / lo);
    }

    // ---- bypass is a true pass-through ----
    {
        setParam (proc, "g_bypass", 1.0f);
        proc.reset();

        juce::AudioBuffer<float> a (2, 512), b (2, 512);
        juce::MidiBuffer midi;
        for (int i = 0; i < 512; ++i)
        {
            const float s = std::sin ((float) i * 0.05f) * 0.5f;
            a.setSample (0, i, s); a.setSample (1, i, s);
            b.setSample (0, i, s); b.setSample (1, i, s);
        }
        proc.processBlock (a, midi);

        double worst = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                worst = juce::jmax (worst, (double) std::abs (a.getSample (ch, i) - b.getSample (ch, i)));

        check (worst < 1.0e-6, "bypass passes audio untouched", worst);
        setParam (proc, "g_bypass", 0.0f);
    }

    // ---- state round-trip ----
    {
        setParam (proc, "g_mix", 73.0f);
        setParam (proc, "l2_flt_cutoff", 3200.0f);

        juce::MemoryBlock state;
        proc.getStateInformation (state);

        setParam (proc, "g_mix", 12.0f);
        setParam (proc, "l2_flt_cutoff", 200.0f);

        proc.setStateInformation (state.getData(), (int) state.getSize());

        const float mix = proc.apvts.getRawParameterValue ("g_mix")->load();
        const float cut = proc.apvts.getRawParameterValue ("l2_flt_cutoff")->load();

        check (std::abs (mix - 73.0f) < 0.01f, "state restores master mix", mix);
        check (std::abs (cut - 3200.0f) < 0.5f, "state restores module parameters", cut);
    }

    // ---- every module runs clean through the processor ----
    {
        bool allFinite = true;
        for (int t = 1; t <= kNumModuleTypes; ++t)
        {
            proc.reset();
            setParam (proc, "l1_type", (float) t);
            setParam (proc, "l1_mix", 100.0f);

            juce::AudioBuffer<float> buf (2, 512);
            render (proc, buf, 40, 220.0f);

            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 512; ++i)
                    if (! std::isfinite (buf.getSample (ch, i)))
                        allFinite = false;
        }
        check (allFinite, "all 12 module types process without NaN");
    }

    // ---- user preset save / load / delete ----
    {
        const int before = (int) proc.presets.getEntries().size();

        setParam (proc, "g_output", -6.0f);
        const bool saved = proc.presets.saveCurrent ("SHIFTR Test Preset", "User");
        check (saved, "user preset writes to disk");

        setParam (proc, "g_output", 0.0f);

        int idx = -1;
        for (int i = 0; i < (int) proc.presets.getEntries().size(); ++i)
            if (proc.presets.getEntries()[(size_t) i].name == "SHIFTR Test Preset")
                idx = i;

        check (idx >= 0, "user preset appears in the library");
        check ((int) proc.presets.getEntries().size() == before + 1, "library grew by one");
        check (idx >= 0 && proc.presets.getEntries()[(size_t) idx].file.getFileExtension() == ".shiftr",
               "preset uses the .shiftr extension");

        const bool loaded = proc.presets.loadIndex (idx);
        const float out = proc.apvts.getRawParameterValue ("g_output")->load();

        check (loaded, "user preset loads");
        check (std::abs (out + 6.0f) < 0.01f, "user preset restores parameters", out);

        check (proc.presets.deleteIndex (idx), "user preset deletes");
        check ((int) proc.presets.getEntries().size() == before, "library returns to its original size");
    }

    std::printf ("------------------------------------------\n");
    if (failures == 0) std::printf ("ALL PROCESSOR TESTS PASSED\n");
    else std::printf ("%d FAILURE(S)\n", failures);

    return failures == 0 ? 0 : 1;
}
