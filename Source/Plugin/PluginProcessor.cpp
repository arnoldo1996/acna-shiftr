#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"
#include "DSP/Dsp.h"

using namespace shiftr;

//==============================================================================
ShiftrProcessor::ShiftrProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout()),
      presets (*this)
{
    ph.build (apvts);
    shared.reset();
    applyInitPatch();
    bank.renderAll();
}

//==============================================================================
bool ShiftrProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    const auto& in = layouts.getMainInputChannelSet();
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()
        && in != juce::AudioChannelSet::disabled())
        return false;

    return true;
}

//==============================================================================
void ShiftrProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    freePhase = 0.0;
    lastPpq = -1.0;
    wasPlaying = false;

    dryBuf.setSize (juce::jmax (2, getTotalNumOutputChannels()), juce::jmax (samplesPerBlock, 64));
    modBuf.setSize (kNumSources, juce::jmax (samplesPerBlock, 64));
    scEnvBuf.setSize (4, juce::jmax (samplesPerBlock, 64));

    layers.prepare (sampleRate, samplesPerBlock);
    sidechain.prepare (sampleRate);
    sequencer.prepare (sampleRate);

    bank.renderAll();
}

//==============================================================================
static void applyGain (juce::AudioBuffer<float>& b, int n, float g)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        juce::FloatVectorOperations::multiply (b.getWritePointer (ch), g, n);
}

//==============================================================================
void ShiftrProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    const int numOut = getTotalNumOutputChannels();

    for (int ch = buffer.getNumChannels(); ch < numOut; ++ch)
        buffer.clear (ch, 0, n);

    if (n <= 0 || numOut <= 0)
        return;

    // ---- transport ----
    double bpm = *ph.g[gBpm];
    double ppq = 0.0;
    bool playingNow = false;
    bool valid = false;

    if (auto* phd = getPlayHead())
    {
        if (auto pos = phd->getPosition())
        {
            if (pos->getBpm().hasValue())
                bpm = *pos->getBpm();

            if (pos->getPpqPosition().hasValue())
            {
                ppq = *pos->getPpqPosition();
                valid = true;
            }
            playingNow = pos->getIsPlaying();
        }
    }

    if (*ph.g[gTempoSource] > 0.5f)
        bpm = *ph.g[gBpm];

    bpm = juce::jlimit (20.0, 300.0, bpm);

    // ---- midi ----
    struct Retrig { int sample; int lane; };
    std::array<Retrig, 64> retrigs {};
    int nRetrig = 0;

    auto addRetrig = [&] (int sample, int lane)
    {
        if (nRetrig < (int) retrigs.size())
            retrigs[(size_t) nRetrig++] = { juce::jlimit (0, n, sample), lane };
    };

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int pos = meta.samplePosition;

        if (msg.isNoteOn())
        {
            lastNote.store (msg.getNoteNumber());
            velocity.store (msg.getFloatVelocity());

            for (int l = 0; l < kNumLanes; ++l)
                if ((int) *ph.lane[(size_t) l][lsRetrigger] == 1)
                    addRetrig (pos, l);
        }
        else if (msg.isController() && msg.getControllerNumber() == 1)
        {
            modWheel.store (msg.getControllerValue() / 127.0f);
        }
    }

    // ---- retrigger on transport start / loop ----
    if (valid && playingNow)
    {
        const bool started = ! wasPlaying;
        const bool looped = (lastPpq >= 0.0 && ppq < lastPpq - 0.0001);

        if (started || looped)
            for (int l = 0; l < kNumLanes; ++l)
                if ((int) *ph.lane[(size_t) l][lsRetrigger] == 0)
                    sequencer.retrigger (l, ppq);

        lastPpq = ppq;
    }

    wasPlaying = playingNow;
    playing.store (playingNow);
    hostBpm.store (bpm);
    hostPpq.store (ppq);

    const double basePpq = (valid && playingNow) ? ppq : freePhase;

    // ---- dry copy / bypass ----
    const bool bypassed = *ph.g[gBypass] > 0.5f;

    for (int ch = 0; ch < numOut; ++ch)
        dryBuf.copyFrom (ch, 0, buffer, ch, 0, n);

    // ---- sidechain analysis ----
    const float* scL = nullptr;
    const float* scR = nullptr;

    if (auto* bus = getBus (true, 1))
    {
        if (bus->isEnabled() && bus->getNumberOfChannels() > 0)
        {
            auto sc = getBusBuffer (buffer, true, 1);
            if (sc.getNumChannels() > 0 && sc.getNumSamples() >= n)
            {
                scL = sc.getReadPointer (0);
                scR = sc.getNumChannels() > 1 ? sc.getReadPointer (1) : scL;
            }
        }
    }

    scParams.external = *ph.sc[scSource] < 0.5f;

    if (scL == nullptr || ! scParams.external)
    {
        scL = buffer.getReadPointer (0);
        scR = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : scL;
    }

    scParams.inputGain   = *ph.sc[scInputGain];
    scParams.hpFreq      = *ph.sc[scHpFreq];
    scParams.hpSlope     = (int) *ph.sc[scHpSlope];
    scParams.band        = (int) *ph.sc[scBand];
    scParams.lowOn       = *ph.sc[scLowOn] > 0.5f;
    scParams.lowGain     = *ph.sc[scLowGain];
    scParams.midOn       = *ph.sc[scMidOn] > 0.5f;
    scParams.midGain     = *ph.sc[scMidGain];
    scParams.highOn      = *ph.sc[scHighOn] > 0.5f;
    scParams.highGain    = *ph.sc[scHighGain];
    scParams.trigger     = (int) *ph.sc[scTrigger];
    scParams.sensitivity = *ph.sc[scSensitivity];
    scParams.threshold   = *ph.sc[scThreshold];
    scParams.attack      = *ph.sc[scAttack];
    scParams.release     = *ph.sc[scRelease];
    scParams.hysteresis  = *ph.sc[scHysteresis];
    scParams.refractory  = *ph.sc[scRefractory];

    const int trigSample = sidechain.process (scL, scR, n, scParams, scEnvBuf.getWritePointer (0));

    if (trigSample >= 0)
        for (int l = 0; l < kNumLanes; ++l)
            if ((int) *ph.lane[(size_t) l][lsRetrigger] == 2)
                addRetrig (trigSample, l);

    // ---- lane snapshots ----
    for (int l = 0; l < kNumLanes; ++l)
    {
        auto& s = laneSnaps[l];
        s.enabled   = *ph.lane[(size_t) l][lsEnabled] > 0.5f;
        s.steps     = (int) *ph.lane[(size_t) l][lsSteps];
        s.grid      = (int) *ph.lane[(size_t) l][lsGrid];
        s.rate      = *ph.lane[(size_t) l][lsRate];
        s.swing     = *ph.lane[(size_t) l][lsSwing];
        s.direction = (int) *ph.lane[(size_t) l][lsDirection];
        s.retrigger = (int) *ph.lane[(size_t) l][lsRetrigger];
        s.smooth    = *ph.lane[(size_t) l][lsSmooth];
        s.polarity  = (int) *ph.lane[(size_t) l][lsPolarity];
        s.phase     = *ph.lane[(size_t) l][lsPhase];
        s.level     = *ph.lane[(size_t) l][lsLevel];

        for (int k = 0; k < kMaxSteps; ++k)
        {
            s.stepShape[(size_t) k]   = shared.stepShape[(size_t) l][(size_t) k].load();
            s.stepLevel[(size_t) k]   = shared.stepLevel[(size_t) l][(size_t) k].load();
            s.stepFlags[(size_t) k]   = shared.stepFlags[(size_t) l][(size_t) k].load();
            s.stepRatchet[(size_t) k] = shared.stepRatchet[(size_t) l][(size_t) k].load();
            s.stepProb[(size_t) k]    = shared.stepProb[(size_t) l][(size_t) k].load();
        }
    }

    if (bypassed)
    {
        // keep analysis running so the UI is alive, but skip audio processing
    }
    else
    {
        // Render lanes in segments split at sample-accurate retrigger events.
        const double ppqPerSample = bpm / (60.0 * sr);

        // insertion sort by sample position
        for (int i = 1; i < nRetrig; ++i)
        {
            const auto key = retrigs[(size_t) i];
            int j = i - 1;
            while (j >= 0 && retrigs[(size_t) j].sample > key.sample)
            {
                retrigs[(size_t) (j + 1)] = retrigs[(size_t) j];
                --j;
            }
            retrigs[(size_t) (j + 1)] = key;
        }

        auto renderSegment = [&] (int start, int len)
        {
            if (len <= 0)
                return;
            sequencer.render (laneSnaps,
                              basePpq + start * ppqPerSample,
                              freePhase + start * ppqPerSample,
                              bpm, bank,
                              modBuf.getWritePointer (0) + start, len, n);
        };

        int cursor = 0;
        for (int i = 0; i < nRetrig; ++i)
        {
            const int s = juce::jlimit (0, n, retrigs[(size_t) i].sample);
            renderSegment (cursor, s - cursor);
            cursor = juce::jmax (cursor, s);
            sequencer.retrigger (retrigs[(size_t) i].lane, basePpq + s * ppqPerSample);
        }
        renderSegment (cursor, n - cursor);
        const float* sc0 = scEnvBuf.getReadPointer (0);
        const float* sc1 = scEnvBuf.getReadPointer (1);
        const float* sc2 = scEnvBuf.getReadPointer (2);
        const float* sc3 = scEnvBuf.getReadPointer (3);

        for (int i = 0; i < n; ++i)
        {
            modBuf.getWritePointer (8)[i]  = sc0[i];
            modBuf.getWritePointer (9)[i]  = sc1[i];
            modBuf.getWritePointer (10)[i] = sc2[i];
            modBuf.getWritePointer (11)[i] = sc3[i];
            modBuf.getWritePointer (12)[i] = velocity.load();
            modBuf.getWritePointer (13)[i] = modWheel.load();
            modBuf.getWritePointer (14)[i] = *ph.g[gMacro1];
            modBuf.getWritePointer (15)[i] = *ph.g[gMacro2];
            modBuf.getWritePointer (16)[i] = *ph.g[gMacro3];
            modBuf.getWritePointer (17)[i] = *ph.g[gMacro4];
        }

        buildSnapshots (bpm, lastNote.load());
        layers.process (buffer, n, layerSnaps, modBuf.getReadPointer (0), n);
    }

    // ---- master mix / output ----
    const float mix = juce::jlimit (0.0f, 1.0f, *ph.g[gMix] / 100.0f);
    const float outGain = dbToGain (*ph.g[gOutput]);

    for (int ch = 0; ch < numOut && ch < buffer.getNumChannels(); ++ch)
    {
        float* wet = buffer.getWritePointer (ch);
        const float* dry = dryBuf.getReadPointer (juce::jmin (ch, dryBuf.getNumChannels() - 1));

        if (bypassed)
            juce::FloatVectorOperations::copy (wet, dry, n);
        else
            for (int i = 0; i < n; ++i)
                wet[i] = (dry[i] * (1.0f - mix) + wet[i] * mix) * outGain;
    }

    // ---- metering / UI ----
    float peakL = 0.0f, peakR = 0.0f;
    if (buffer.getNumChannels() > 0) peakL = buffer.getMagnitude (0, 0, n);
    if (buffer.getNumChannels() > 1) peakR = buffer.getMagnitude (1, 0, n);
    else peakR = peakL;

    inPeakL.store (juce::jmax (peakL, inPeakL.load() * 0.8f));
    inPeakR.store (juce::jmax (peakR, inPeakR.load() * 0.8f));

    shared.masterPeakL.store (inPeakL.load());
    shared.masterPeakR.store (inPeakR.load());

    for (int l = 0; l < kNumLanes; ++l)
        shared.laneValue[(size_t) l].store (laneSnaps[l].enabled ? 1.0f : 0.0f);

    const int pl = laneSnaps[0].enabled ? sequencer.stepOf (0) : -1;
    shared.playheadStep.store ((float) pl);

    freePhase += n * bpm / (60.0 * sr);
    if (freePhase > 1.0e9) freePhase = std::fmod (freePhase, 4.0);
}

//==============================================================================
void ShiftrProcessor::buildSnapshots (double bpm, float note)
{
    for (int li = 0; li < kNumLayers; ++li)
    {
        auto& s = layerSnaps[li];
        auto& L = ph.layers[(size_t) li];

        s.type        = (int) *L.type;
        s.enabled     = *L.enabled > 0.5f;
        s.mix         = *L.mix;
        s.gainDb      = *L.gain;
        s.pan         = *L.pan;
        s.width       = *L.width;
        s.phaseInvert = *L.phaseInvert > 0.5f;
        s.bpm         = bpm;
        s.note        = note;

        for (int i = 0; i < kParamsPerModule; ++i)
            s.base[(size_t) i] = L.mod[(size_t) i] != nullptr ? L.mod[(size_t) i]->load() : 0.0f;

        for (int k = 0; k < kModSlots; ++k)
        {
            s.src[(size_t) k]    = shared.slotSource[(size_t) li][(size_t) k].load();
            s.dst[(size_t) k]    = shared.slotDest[(size_t) li][(size_t) k].load();
            s.slotOn[(size_t) k] = shared.slotEnabled[(size_t) li][(size_t) k].load() != 0;
            s.depth[(size_t) k]  = (L.slotDepth[(size_t) k] != nullptr ? L.slotDepth[(size_t) k]->load() : 0.0f) / 100.0f;
        }
    }
}

//==============================================================================
void ShiftrProcessor::retriggerLane (int lane)
{
    if (lane >= 0 && lane < kNumLanes)
        sequencer.retrigger (lane, hostPpq.load());
}

void ShiftrProcessor::retriggerAll()
{
    for (int l = 0; l < kNumLanes; ++l)
        sequencer.retrigger (l, hostPpq.load());
}

//==============================================================================
void ShiftrProcessor::applyInitPatch()
{
    auto setP = [this] (const juce::String& id, float value)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };

    setP ("ml1_enabled", 1.0f);
    setP ("ml2_enabled", 1.0f);
    setP ("ml3_enabled", 1.0f);
    setP ("l1_type", 1.0f);      // Volume
    setP ("l1_vol_depth", 30.0f);
    setP ("l2_type", 2.0f);      // Filter
    setP ("l2_flt_cutoff", 900.0f);
    setP ("l2_flt_res", 30.0f);
    setP ("l3_type", 12.0f);     // Pan
    setP ("l3_pan_depth", 90.0f);
    setP ("slot1_1_depth", 100.0f);
    setP ("slot2_1_depth", 100.0f);
    setP ("slot3_1_depth", 100.0f);

    shared.slotSource[(size_t) 0][0].store (0);
    shared.slotDest[(size_t) 0][0].store (1);      // Volume depth
    shared.slotEnabled[(size_t) 0][0].store (1);

    shared.slotSource[(size_t) 1][0].store (1);
    shared.slotDest[(size_t) 1][0].store (2);      // Filter cutoff
    shared.slotEnabled[(size_t) 1][0].store (1);

    shared.slotSource[(size_t) 2][0].store (2);
    shared.slotDest[(size_t) 2][0].store (0);      // Pan position
    shared.slotEnabled[(size_t) 2][0].store (1);
}

//==============================================================================
static const char* kPatchNames[] = {
    "Init Motion", "Night Drive", "Hatch Swing", "Glass Motion", "The Nightmare",
    "Slow Bloom", "Gate Runner", "Filter Pulse", "Tape Crush", "Reverse Bloom",
    "Triplet Bounce", "Wide Chorus", "Resonant Bell", "Grain Storm", "Pitch Steps",
    "Dub Chamber", "Stutter Grid", "Deep Hats"
};

static const char* kPatchCategories[] = {
    "Classic", "Classic", "House Hats", "Light", "Chaotic",
    "Light", "Classic", "Filter", "FX", "Creative",
    "Shuffler", "Light", "FX", "Chaotic", "Creative",
    "Classic", "House Hats", "House Hats"
};

int ShiftrProcessor::getNumFactoryPatches() const
{
    return (int) (sizeof (kPatchNames) / sizeof (kPatchNames[0]));
}

juce::String ShiftrProcessor::getFactoryPatchName (int index) const
{
    if (index < 0 || index >= getNumFactoryPatches())
        return kPatchNames[0];
    return kPatchNames[index];
}

juce::String ShiftrProcessor::getFactoryPatchCategory (int index) const
{
    if (index < 0 || index >= getNumFactoryPatches())
        return kPatchCategories[0];
    return kPatchCategories[index];
}

void ShiftrProcessor::loadFactoryPatch (int index)
{
    applyInitPatch();
    currentPatch = juce::jlimit (0, getNumFactoryPatches() - 1, index);

    auto setP = [this] (const juce::String& id, float value)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };

    auto clearSteps = [this] (int lane, int shape)
    {
        for (int s = 0; s < kMaxSteps; ++s)
        {
            shared.stepShape[(size_t) lane][(size_t) s].store (shape);
            shared.stepLevel[(size_t) lane][(size_t) s].store (1.0f);
            shared.stepFlags[(size_t) lane][(size_t) s].store (1);
            shared.stepRatchet[(size_t) lane][(size_t) s].store (1);
            shared.stepProb[(size_t) lane][(size_t) s].store (100.0f);
        }
    };

    auto setStep = [this] (int lane, int step, int shape, float level)
    {
        shared.stepShape[(size_t) lane][(size_t) step].store (shape);
        shared.stepLevel[(size_t) lane][(size_t) step].store (level);
    };

    auto route = [this] (int layer, int slot, int src, int dst, float depth)
    {
        shared.slotSource[(size_t) layer][(size_t) slot].store (src);
        shared.slotDest[(size_t) layer][(size_t) slot].store (dst);
        shared.slotEnabled[(size_t) layer][(size_t) slot].store (1);
        if (auto* p = apvts.getParameter (slotId (layer + 1, slot + 1)))
            p->setValueNotifyingHost (p->convertTo0to1 (depth * 100.0f));
    };

    for (int l = 0; l < kNumLanes; ++l)
        clearSteps (l, 0);

    switch (currentPatch)
    {
        case 1: // Night Drive
            setP ("l2_flt_cutoff", 420.0f);
            setP ("l2_flt_res", 55.0f);
            setP ("ml1_swing", 58.0f);
            setP ("l1_vol_depth", 48.0f);
            setP ("g_bpm", 124.0f);
            for (int s = 0; s < 16; ++s)
                setStep (0, s, 1, (s % 4 == 0) ? 0.35f : 0.9f);
            break;

        case 2: // Hatch Swing
            setP ("g_bpm", 128.0f);
            setP ("ml2_enabled", 0.0f);
            setP ("l1_type", 3.0f);   // Distortion
            setP ("l1_dst_drive", 18.0f);
            setP ("ml1_swing", 72.0f);
            setP ("l2_type", 0.0f);
            setP ("l3_type", 0.0f);
            for (int s = 0; s < 16; s += 2)
                setStep (0, s, 3, 1.0f);
            break;

        case 3: // Glass Motion
            setP ("l1_type", 6.0f);   // Chorus
            setP ("l1_cho_depth", 70.0f);
            setP ("l2_flt_cutoff", 2400.0f);
            setP ("l3_type", 8.0f);   // Delay
            setP ("ml3_smooth", 40.0f);
            setP ("ml3_swing", 25.0f);
            break;

        case 4: // The Nightmare
            setP ("ml1_rate", 0.75f);
            setP ("ml2_rate", 1.5f);
            setP ("l2_flt_cutoff", 300.0f);
            setP ("l2_flt_res", 80.0f);
            setP ("l2_flt_slope", 2.0f);
            setP ("l3_type", 3.0f);
            setP ("l3_dst_mode", 3.0f);   // Fold
            setP ("l3_dst_drive", 30.0f);
            setP ("ml3_direction", 3.0f); // Random
            setP ("ml3_swing", 45.0f);
            break;

        case 5: // Slow Bloom
            setP ("g_bpm", 92.0f);
            setP ("ml1_grid", 2.0f);
            setP ("ml1_steps", 8.0f);
            setP ("ml1_smooth", 90.0f);
            setP ("l2_flt_cutoff", 600.0f);
            setP ("l2_flt_res", 45.0f);
            setP ("l4_type", 7.0f);       // Reverb
            route (3, 0, 0, 1, 0.8f);
            break;

        case 6: // Gate Runner
            setP ("l1_vol_mode", 1.0f);   // Gate
            setP ("l1_vol_depth", 60.0f);
            setP ("l1_vol_smooth", 3.0f);
            setP ("ml1_grid", 4.0f);
            for (int s = 0; s < 16; ++s)
                setStep (0, s, 2, (s % 2 == 0) ? 1.0f : 0.0f);
            break;

        case 7: // Filter Pulse
            setP ("l1_type", 0.0f);
            setP ("l2_type", 2.0f);
            setP ("l2_flt_type", 0.0f);
            setP ("l2_flt_slope", 1.0f);
            setP ("l2_flt_cutoff", 260.0f);
            setP ("l2_flt_res", 62.0f);
            setP ("ml2_grid", 3.0f);
            route (1, 0, 1, 2, 1.0f);
            break;

        case 8: // Tape Crush
            setP ("l1_vol_depth", 20.0f);
            setP ("l3_type", 3.0f);
            setP ("l3_dst_mode", 5.0f);   // Crush
            setP ("l3_dst_bits", 6.0f);
            setP ("l3_dst_downsample", 8.0f);
            setP ("ml3_grid", 4.0f);
            route (2, 0, 2, 4, 0.7f);
            break;

        case 9: // Reverse Bloom
            setP ("g_bpm", 100.0f);
            setP ("ml1_grid", 2.0f);
            setP ("ml1_steps", 4.0f);
            setP ("ml1_smooth", 120.0f);
            setP ("l2_flt_cutoff", 1200.0f);
            setP ("l4_type", 7.0f);
            route (3, 0, 0, 2, 0.9f);
            for (int s = 0; s < 4; ++s)
                setStep (0, s, 8, 0.6f + 0.1f * (float) s);
            break;

        case 10: // Triplet Bounce
            setP ("ml1_grid", 11.0f);   // 1/16T
            setP ("ml1_rate", 1.0f);
            setP ("l1_vol_depth", 42.0f);
            setP ("l2_flt_cutoff", 900.0f);
            for (int s = 0; s < 12; ++s)
                setStep (0, s, 7, (s % 3 == 0) ? 1.0f : 0.45f);
            break;

        case 11: // Wide Chorus
            setP ("l1_type", 6.0f);
            setP ("l1_cho_width", 190.0f);
            setP ("l1_cho_depth", 55.0f);
            setP ("l1_cho_rate", 0.22f);
            setP ("l3_type", 12.0f);      // Pan
            setP ("ml3_grid", 1.0f);      // 1/2 note
            setP ("ml3_smooth", 140.0f);
            setP ("l3_pan_depth", 45.0f);
            break;

        case 12: // Resonant Bell
            setP ("l3_type", 9.0f);       // Resonator
            setP ("l3_res_root", 60.0f);
            setP ("l3_res_chord", 4.0f);  // Minor 7
            setP ("l3_res_decay", 900.0f);
            setP ("l3_res_voices", 5.0f);
            setP ("ml3_grid", 1.0f);
            setP ("ml3_steps", 4.0f);
            setP ("g_mix", 85.0f);
            route (2, 0, 2, 0, 0.3f);
            break;

        case 13: // Grain Storm
            setP ("l3_type", 10.0f);      // Particle
            setP ("l3_prt_density", 62.0f);
            setP ("l3_prt_spray", 65.0f);
            setP ("l3_prt_pitch", 7.0f);
            setP ("l3_prt_size", 120.0f);
            setP ("ml3_direction", 3.0f);
            setP ("ml3_smooth", 30.0f);
            setP ("l2_flt_cutoff", 3200.0f);
            break;

        case 14: // Pitch Steps
            setP ("l3_type", 11.0f);      // Pitch
            setP ("l3_ptc_semitones", -12.0f);
            setP ("ml3_grid", 3.0f);      // 1/8
            setP ("ml3_steps", 4.0f);
            setP ("ml3_smooth", 2.0f);
            for (int s = 0; s < 4; ++s)
                setStep (2, s, 2, (s % 2 == 0) ? 1.0f : 0.0f);
            route (2, 0, 2, 0, 0.25f);
            break;

        case 15: // Dub Chamber
            setP ("l1_vol_depth", 26.0f);
            setP ("l3_type", 8.0f);       // Delay
            setP ("l3_dly_division", 3.0f);
            setP ("l3_dly_feedback", 72.0f);
            setP ("l3_dly_pingpong", 100.0f);
            setP ("l3_dly_highCut", 4200.0f);
            setP ("l4_type", 7.0f);       // Reverb
            setP ("l4_rev_decay", 5.5f);
            setP ("l4_rev_predelay", 45.0f);
            break;

        case 16: // Stutter Grid
            setP ("l1_vol_mode", 1.0f);
            setP ("l1_vol_depth", 55.0f);
            setP ("l1_vol_smooth", 1.5f);
            setP ("ml1_grid", 5.0f);      // 1/32
            setP ("ml1_steps", 8.0f);
            for (int s = 0; s < 8; ++s)
            {
                setStep (0, s, 4, 1.0f);
                shared.stepRatchet[(size_t) 0][(size_t) s].store ((s % 4 == 0) ? 3 : 1);
            }
            break;

        case 17: // Deep Hats
            setP ("l1_vol_mode", 1.0f);
            setP ("l1_vol_depth", 38.0f);
            setP ("l1_vol_smooth", 2.0f);
            setP ("l2_type", 2.0f);
            setP ("l2_flt_type", 1.0f);   // HP
            setP ("l2_flt_cutoff", 240.0f);
            setP ("l2_flt_res", 30.0f);
            setP ("ml1_grid", 4.0f);
            setP ("ml2_grid", 5.0f);
            break;

        default: break;
    }

    bank.renderAll();
}

//==============================================================================
void ShiftrProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("SHIFTR");
    saveStateToTree (root);
    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void ShiftrProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.isValid() && tree.hasType ("SHIFTR"))
            loadStateFromTree (tree);
    }
}

//==============================================================================
juce::AudioProcessorEditor* ShiftrProcessor::createEditor()
{
    return new ShiftrEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ShiftrProcessor();
}
