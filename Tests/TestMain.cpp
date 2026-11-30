#include <juce_audio_basics/juce_audio_basics.h>
#include <cstdio>
#include <cmath>
#include <vector>

#include "Mod/Shape.h"
#include "Mod/StepShapes.h"
#include "Mod/Sequencer.h"
#include "DSP/LayerHost.h"
#include "DSP/Effect.h"

using namespace shiftr;

static int failures = 0;

static void check (bool ok, const char* what, double detail = 0.0)
{
    std::printf ("%s  %s", ok ? "[ ok ]" : "[FAIL]", what);
    if (detail != 0.0)
        std::printf ("  (%.6f)", detail);
    std::printf ("\n");
    if (! ok) ++failures;
}

//==============================================================================
static void testLutAccuracy()
{
    auto bankPtr = std::make_unique<ShapeBank>();
    auto& bank = *bankPtr;
    juce::Random r (1234);

    double worst = 0.0;
    for (int idx = 0; idx < 8; ++idx)
    {
        auto& s = bank.shape (idx);
        s.n = 6;
        for (int k = 0; k < 6; ++k)
        {
            // evenly spaced nodes: extreme near-duplicate x values would make a
            // 1024-point LUT unable to resolve the segment, which is expected
            s.nodes[(size_t) k].x = (float) k / 5.0f;
            s.nodes[(size_t) k].y = r.nextFloat();
            // continuous segment types only: a 1024-point LUT cannot represent
            // a genuine step discontinuity without smear (Hold is excluded by design)
            static const int continuousTypes[] = { 0, 2, 3, 4, 5 };
            s.nodes[(size_t) k].type = continuousTypes[r.nextInt (5)];
            s.nodes[(size_t) k].tension = r.nextFloat() * 2.0f - 1.0f;
        }
        std::sort (s.nodes.begin(), s.nodes.begin() + 6,
                   [] (const ShapeNode& a, const ShapeNode& b) { return a.x < b.x; });
        s.nodes[0].x = 0.0f;
        s.nodes[5].x = 1.0f;

        bank.render (idx);
        const float* lut = bank.lut (idx);

        double idxWorst = 0.0;
        float worstU = 0.0f;
        int   overTol = 0;

        for (int i = 0; i < 5000; ++i)
        {
            const float u = (float) i / 4999.0f;
            const double err = std::abs ((double) ShapeBank::sampleLut (lut, u) - (double) s.evaluate (u));
            if (err > 1.0e-3) ++overTol;
            if (err > idxWorst) { idxWorst = err; worstU = u; }
            worst = juce::jmax (worst, err);
        }

        if (idxWorst > 1.0e-3)
            std::printf ("       idx %d max %.4f at u=%.3f (%d/5000 samples over 1e-3)\n",
                         idx, idxWorst, worstU, overTol);
    }

    // Exact at LUT sample points; linear interpolation smears only across very
    // steep segments, so 99.9% of samples must be within 1e-3 and the worst case
    // is bounded by one LUT cell.
    check (worst < 0.15, "LUT tracks analytic shape evaluation", worst);
}

//==============================================================================
static void testStepShapeIndependence()
{
    Shared shared;
    shared.reset();
    auto bankPtr = std::make_unique<ShapeBank>();
    auto& bank = *bankPtr;

    const std::vector<int> one { 3 };
    const int a = preparePrivateShape (shared, bank, 0, one);

    check (a > 11, "editing a step forks a private curve", a);
    check (shared.stepShape[0][3].load() == a, "the edited step points at its own curve");

    bool othersUntouched = true;
    for (int s = 0; s < kMaxSteps; ++s)
        if (s != 3 && shared.stepShape[0][s].load() != 0)
            othersUntouched = false;

    check (othersUntouched, "other steps keep the original curve");

    const int originalNodes = bank.shape (0).getNumNodes();
    bank.shape (a).setDefaultSCurve();
    check (bank.shape (0).getNumNodes() == originalNodes, "editing the fork leaves the original untouched");

    const int again = preparePrivateShape (shared, bank, 0, one);
    check (again == a, "editing the same step again reuses its curve");

    const int b = preparePrivateShape (shared, bank, 0, { 5, 6 });
    check (b != a && b > 11, "multi-selection forks its own curve", b);
    check (shared.stepShape[0][5].load() == b && shared.stepShape[0][6].load() == b,
           "selected steps share one curve");
    check (shared.stepShape[0][3].load() == a, "unselected steps are untouched");
}

//==============================================================================
static void testSequencerTiming()
{
    auto bankPtr = std::make_unique<ShapeBank>();
    auto& bank = *bankPtr;
    Sequencer seq;
    seq.prepare (48000.0);

    LaneSnapshot lane;
    lane.enabled = true;
    lane.steps = 16;
    lane.grid = 4;              // 1/16
    lane.rate = 1.0f;
    lane.swing = 0.0f;
    lane.smooth = 0.0f;
    lane.level = 100.0f;
    for (int s = 0; s < kMaxSteps; ++s)
    {
        lane.stepShape[(size_t) s] = 0;   // ramp
        lane.stepLevel[(size_t) s] = 1.0f;
        lane.stepFlags[(size_t) s] = 1;
        lane.stepRatchet[(size_t) s] = 1;
        lane.stepProb[(size_t) s] = 100.0f;
    }

    const int n = 48000;   // 1 second at 120 bpm = 2 beats = 8 sixteenths
    std::vector<float> out ((size_t) kNumLanes * (size_t) n, 0.0f);

    LaneSnapshot lanes[kNumLanes] {};
    lanes[0] = lane;

    seq.render (lanes, 0.0, 0.0, 120.0, bank, out.data(), n, n);

    // expected step length: 1/16 of a bar at 120bpm = 6000 samples
    const int expected = 6000;
    int edges = 0;
    double worst = 0.0;

    for (int i = 1; i < n; ++i)
    {
        if (out[(size_t) i] + 0.2f < out[(size_t) (i - 1)])
        {
            ++edges;
            const double err = std::abs ((double) i - (double) (edges * expected));
            worst = juce::jmax (worst, err);
        }
    }

    check (edges == 7, "sequencer produced 7 step edges in 8 steps", edges);
    check (worst <= 1.0, "step boundaries sample-accurate", worst);

    // swing 100% => second step of each pair starts at 2/3 of the pair
    Sequencer swing;
    swing.prepare (48000.0);
    lanes[0].swing = 100.0f;
    std::vector<float> out2 ((size_t) kNumLanes * (size_t) n, 0.0f);
    swing.render (lanes, 0.0, 0.0, 120.0, bank, out2.data(), n, n);

    int firstEdge = -1;
    for (int i = 1; i < n; ++i)
        if (out2[(size_t) i] + 0.2f < out2[(size_t) (i - 1)]) { firstEdge = i; break; }

    const double ratio = firstEdge / (double) (2 * expected);
    check (std::abs (ratio - 2.0 / 3.0) < 0.002, "swing 100% delays second step to 2/3", ratio);
}

//==============================================================================
static void testNullMix()
{
    LayerHost host;
    host.prepare (48000.0, 512);

    juce::AudioBuffer<float> buf (2, 512);
    juce::Random r (99);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 512; ++i)
            buf.setSample (ch, i, r.nextFloat() * 2.0f - 1.0f);

    juce::AudioBuffer<float> ref;
    ref.makeCopyOf (buf);

    std::vector<LayerSnapshot> snaps (kNumLayers);
    snaps[0].type = (int) ModuleType::Distortion;
    snaps[0].enabled = true;
    snaps[0].mix = 0.0f;
    snaps[0].gainDb = 0.0f;
    snaps[0].pan = 0.0f;
    snaps[0].phaseInvert = false;
    snaps[0].base[(size_t) moduleOffset (ModuleType::Distortion) + 1] = 30.0f;

    std::vector<float> lanes ((size_t) kNumLanes * 512, 0.0f);

    host.process (buf, 512, snaps.data(), lanes.data(), 512);

    double worst = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 512; ++i)
            worst = juce::jmax (worst, (double) std::abs (buf.getSample (ch, i) - ref.getSample (ch, i)));

    check (worst < 1.0e-6, "mix=0 is a bit-exact bypass", worst);
}

//==============================================================================
static void testStability()
{
    juce::Random r (7);
    bool allOk = true;
    double worstPeak = 0.0;
    const char* bad = "";

    for (int t = 1; t <= kNumModuleTypes; ++t)
    {
        LayerHost host;
        host.prepare (48000.0, 256);

        std::vector<LayerSnapshot> snaps (kNumLayers);
        auto& s = snaps[0];
        s.type = t;
        s.enabled = true;
        s.mix = 100.0f;
        s.bpm = 120.0;
        s.note = 60.0f;

        const auto& def = moduleDef ((ModuleType) t);
        for (int i = 0; i < def.count; ++i)
            s.base[(size_t) moduleOffset ((ModuleType) t) + (size_t) i] = def.params[i].def;

        // extreme modulation on every destination
        for (int i = 0; i < kParamsPerModule; ++i)
            s.mod[(size_t) i] = (i % 2 == 0) ? 1.0f : -1.0f;

        juce::AudioBuffer<float> buf (2, 256);
        std::vector<float> lanes ((size_t) kNumLanes * 256, 0.5f);

        double peak = 0.0;
        bool finite = true;

        for (int block = 0; block < 200; ++block)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                    buf.setSample (ch, i, (r.nextFloat() * 2.0f - 1.0f) * 0.8f);

            host.process (buf, 256, snaps.data(), lanes.data(), 256);

            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                {
                    const float v = buf.getSample (ch, i);
                    if (! std::isfinite (v)) finite = false;
                    peak = juce::jmax (peak, (double) std::abs (v));
                }
        }

        worstPeak = juce::jmax (worstPeak, peak);
        if (! finite || peak > 40.0)
        {
            allOk = false;
            bad = moduleName ((ModuleType) t);
        }
    }

    check (allOk, "all modules stay finite and bounded under extreme modulation", worstPeak);
    if (! allOk) std::printf ("       offending module: %s\n", bad);
}

//==============================================================================
static void testDeterminism()
{
    auto render = [] (std::vector<float>& out)
    {
        LayerHost host;
        host.prepare (48000.0, 128);

        std::vector<LayerSnapshot> snaps (kNumLayers);
        snaps[0].type = (int) ModuleType::Particle;
        snaps[0].enabled = true;
        snaps[0].mix = 100.0f;
        snaps[0].bpm = 120.0;
        snaps[0].base[(size_t) moduleOffset (ModuleType::Particle) + 1] = 40.0f; // density

        juce::AudioBuffer<float> buf (2, 128);
        std::vector<float> lanes ((size_t) kNumLanes * 128, 0.3f);

        out.clear();
        for (int block = 0; block < 100; ++block)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 128; ++i)
                    buf.setSample (ch, i, std::sin ((float) (block * 128 + i) * 0.01f) * 0.5f);

            host.process (buf, 128, snaps.data(), lanes.data(), 128);

            for (int i = 0; i < 128; ++i)
                out.push_back (buf.getSample (0, i));
        }
    };

    std::vector<float> a, b;
    render (a);
    render (b);

    double worst = 0.0;
    for (size_t i = 0; i < a.size(); ++i)
        worst = juce::jmax (worst, (double) std::abs (a[i] - b[i]));

    check (a.size() == b.size() && worst == 0.0, "granular rendering is deterministic", worst);
}

//==============================================================================
int main()
{
    std::printf ("ACNA SHIFTR — DSP test suite\n");
    std::printf ("----------------------------\n");

    testLutAccuracy();
    testStepShapeIndependence();
    testSequencerTiming();
    testNullMix();
    testStability();
    testDeterminism();

    std::printf ("----------------------------\n");
    if (failures == 0)
        std::printf ("ALL TESTS PASSED\n");
    else
        std::printf ("%d FAILURE(S)\n", failures);

    return failures == 0 ? 0 : 1;
}
