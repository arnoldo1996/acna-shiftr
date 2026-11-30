#include "Core/Params.h"

namespace shiftr
{

//==============================================================================
// Module parameter tables. Order defines the 80-slot slice layout.
//==============================================================================
static const ParamDef volParams[] = {
    { "mode",      "Mode",       kChoice, 0, 3, 0, 0, "Duck,Gate,Expand,Trim", true },
    { "depth",     "Depth",      kFloat,  0, 60, 24, 0, nullptr, true },
    { "floor",     "Floor",      kFloat, -60, 0, -60, 0, nullptr, true },
    { "curve",     "Curve",      kChoice, 0, 3, 1, 0, "Linear,Exponential,S-Curve,Logarithmic", true },
    { "smooth",    "Smoothing",  kFloat,  0.5f, 100, 10, 10, nullptr, true },
    { "panFollow", "Pan Follow", kFloat,  0, 100, 0, 0, nullptr, true },
};

static const ParamDef fltParams[] = {
    { "type",     "Type",      kChoice, 0, 4, 0, 0, "Lowpass,Highpass,Bandpass,Notch,Peak", true },
    { "slope",    "Slope",     kChoice, 0, 2, 1, 0, "12 dB,24 dB,48 dB", true },
    { "cutoff",   "Cutoff",    kFloat,  20, 20000, 1000, 1000, nullptr, true },
    { "res",      "Resonance", kFloat,  0, 100, 20, 0, nullptr, true },
    { "drive",    "Drive",     kFloat,  0, 24, 0, 0, nullptr, true },
    { "keytrack", "Keytrack",  kFloat, -100, 100, 0, 0, nullptr, true },
};

static const ParamDef dstParams[] = {
    { "mode",       "Mode",        kChoice, 0, 5, 0, 0, "Soft,Tube,Fuzz,Fold,Rectify,Crush", true },
    { "drive",      "Drive",       kFloat,  0, 48, 12, 12, nullptr, true },
    { "bias",       "Bias",        kFloat, -1, 1, 0, 0, nullptr, true },
    { "tone",       "Tone",        kFloat,  0, 100, 50, 50, nullptr, true },
    { "bits",       "Bits",        kInt,    1, 16, 16, 0, nullptr, true },
    { "downsample", "Downsample",  kInt,    1, 64, 1, 0, nullptr, true },
    { "outTrim",    "Output Trim", kFloat, -24, 0, 0, 0, nullptr, true },
};

static const ParamDef phsParams[] = {
    { "stages",   "Stages",   kChoice, 0, 4, 2, 0, "2,4,6,8,12", true },
    { "center",   "Center",   kFloat,  100, 8000, 700, 700, nullptr, true },
    { "depth",    "Depth",    kFloat,  0, 100, 60, 0, nullptr, true },
    { "feedback", "Feedback", kFloat, -95, 95, 40, 0, nullptr, true },
    { "rate",     "Rate",     kFloat,  0.01f, 20, 0.2f, 1, nullptr, true },
    { "spread",   "Spread",   kFloat,  0, 180, 0, 0, nullptr, true },
};

static const ParamDef flgParams[] = {
    { "delay",       "Delay",        kFloat, 0.05f, 20, 2, 1, nullptr, true },
    { "depth",       "Depth",        kFloat, 0, 100, 50, 0, nullptr, true },
    { "feedback",    "Feedback",     kFloat, -95, 95, 45, 0, nullptr, true },
    { "rate",        "Rate",         kFloat, 0.01f, 10, 0.1f, 1, nullptr, true },
    { "spread",      "Spread",       kFloat, 0, 180, 90, 0, nullptr, true },
    { "throughZero", "Through Zero", kBool,  0, 1, 0, 0, nullptr, true },
};

static const ParamDef choParams[] = {
    { "voices", "Voices", kInt,   1, 4, 3, 0, nullptr, true },
    { "delay",  "Delay",  kFloat, 5, 40, 18, 18, nullptr, true },
    { "depth",  "Depth",  kFloat, 0, 100, 35, 0, nullptr, true },
    { "rate",   "Rate",   kFloat, 0.01f, 8, 0.35f, 1, nullptr, true },
    { "spread", "Spread", kFloat, 0, 180, 120, 0, nullptr, true },
    { "width",  "Width",  kFloat, 0, 200, 100, 0, nullptr, true },
};

static const ParamDef dlyParams[] = {
    { "sync",      "Sync",      kBool,  0, 1, 1, 0, nullptr, true },
    { "division",  "Division",  kChoice, 0, 12, 3, 0, "1/1,1/2,1/4,1/8,1/16,1/32,1/4.,1/8.,1/16.,1/4T,1/8T,1/16T,1/32T", true },
    { "time",      "Time",      kFloat, 1, 2000, 350, 350, nullptr, true },
    { "feedback",  "Feedback",  kFloat, 0, 95, 35, 0, nullptr, true },
    { "pingpong",  "Ping-Pong", kFloat, 0, 100, 0, 0, nullptr, true },
    { "lowCut",    "Low Cut",   kFloat, 20, 1000, 80, 80, nullptr, true },
    { "highCut",   "High Cut",  kFloat, 500, 20000, 8000, 3000, nullptr, true },
    { "diffusion", "Diffusion", kFloat, 0, 100, 0, 0, nullptr, true },
    { "modDepth",  "Mod Depth", kFloat, 0, 100, 15, 0, nullptr, true },
    { "modRate",   "Mod Rate",  kFloat, 0.05f, 2, 0.11f, 0.5f, nullptr, true },
};

static const ParamDef revParams[] = {
    { "algorithm",  "Algorithm",  kChoice, 0, 3, 3, 0, "FDN,Room,Plate,Hall", true },
    { "size",       "Size",       kFloat, 0, 100, 55, 0, nullptr, true },
    { "decay",      "Decay",      kFloat, 0.2f, 20, 2.5f, 3, nullptr, true },
    { "predelay",   "Pre-Delay",  kFloat, 0, 200, 20, 0, nullptr, true },
    { "damping",    "Damping",    kFloat, 0, 100, 45, 0, nullptr, true },
    { "diffusion",  "Diffusion",  kFloat, 0, 100, 60, 0, nullptr, true },
    { "lowCut",     "Low Cut",    kFloat, 20, 1000, 100, 100, nullptr, true },
    { "highCut",    "High Cut",   kFloat, 1000, 20000, 12000, 6000, nullptr, true },
    { "width",      "Width",      kFloat, 0, 200, 100, 0, nullptr, true },
    { "modulation", "Modulation", kFloat, 0, 100, 30, 0, nullptr, true },
};

static const ParamDef resParams[] = {
    { "root",        "Root",        kInt,   0, 127, 48, 0, nullptr, true },
    { "chord",       "Chord",       kChoice, 0, 6, 1, 0, "Single,Fifth,Octave,Power,Minor 7,Major 7,Custom", true },
    { "voices",      "Voices",      kInt,   1, 8, 4, 0, nullptr, true },
    { "decay",       "Decay",       kFloat, 10, 2000, 400, 400, nullptr, true },
    { "brightness",  "Brightness",  kFloat, 0, 100, 60, 0, nullptr, true },
    { "inharmonic",  "Inharmonic",  kFloat, 0, 100, 0, 0, nullptr, true },
    { "spread",      "Spread",      kFloat, 0, 100, 50, 0, nullptr, true },
    { "keytrack",    "Keytrack",    kFloat, -100, 100, 100, 0, nullptr, true },
};

static const ParamDef prtParams[] = {
    { "size",        "Size",         kFloat, 5, 500, 80, 80, nullptr, true },
    { "density",     "Density",      kFloat, 1, 100, 25, 25, nullptr, true },
    { "pitch",       "Pitch",        kFloat, -24, 24, 0, 0, nullptr, true },
    { "spray",       "Spray",        kFloat, 0, 100, 20, 0, nullptr, true },
    { "pitchJitter", "Pitch Jitter", kFloat, 0, 100, 10, 0, nullptr, true },
    { "reverse",     "Reverse",      kFloat, 0, 100, 0, 0, nullptr, true },
    { "window",      "Window",       kChoice, 0, 2, 0, 0, "Hann,Tukey,Expo", true },
    { "feedback",    "Feedback",     kFloat, 0, 90, 0, 0, nullptr, true },
};

static const ParamDef ptcParams[] = {
    { "semitones", "Semitones", kFloat, -24, 24, 0, 0, nullptr, true },
    { "window",    "Window",    kFloat, 10, 200, 40, 40, nullptr, true },
    { "formant",   "Formant",   kFloat, 0, 100, 0, 0, nullptr, true },
};

static const ParamDef panParams[] = {
    { "position", "Position", kFloat, -100, 100, 0, 0, nullptr, true },
    { "depth",    "Depth",    kFloat, 0, 100, 100, 0, nullptr, true },
    { "law",      "Law",      kChoice, 0, 1, 1, 0, "Linear,Constant Power", true },
    { "invert",   "Invert",   kBool,  0, 1, 0, 0, nullptr, true },
};

static const ModuleDef kModuleDefs[kNumModuleTypes] = {
    { ModuleType::Volume,     "vol", "Volume",     volParams, 6 },
    { ModuleType::Filter,     "flt", "Filter",     fltParams, 6 },
    { ModuleType::Distortion, "dst", "Distortion", dstParams, 7 },
    { ModuleType::Phaser,     "phs", "Phaser",     phsParams, 6 },
    { ModuleType::Flanger,    "flg", "Flanger",    flgParams, 6 },
    { ModuleType::Chorus,     "cho", "Chorus",     choParams, 6 },
    { ModuleType::Delay,      "dly", "Delay",      dlyParams, 10 },
    { ModuleType::Reverb,     "rev", "Reverb",     revParams, 10 },
    { ModuleType::Resonator,  "res", "Resonator",  resParams, 8 },
    { ModuleType::Particle,   "prt", "Particle",   prtParams, 8 },
    { ModuleType::Pitch,      "ptc", "Pitch",      ptcParams, 3 },
    { ModuleType::Pan,        "pan", "Pan",        panParams, 4 },
};

static int offsetFor (ModuleType t)
{
    int off = 0;
    for (const auto& m : kModuleDefs)
    {
        if (m.type == t)
            return off;
        off += m.count;
    }
    return 0;
}

const ModuleDef& moduleDef (ModuleType t)
{
    for (const auto& m : kModuleDefs)
        if (m.type == t)
            return m;
    return kModuleDefs[0];
}

int moduleOffset (ModuleType t) { return offsetFor (t); }

const char* moduleName (ModuleType t)
{
    switch (t)
    {
        case ModuleType::Empty:      return "Empty";
        case ModuleType::Volume:     return "Volume";
        case ModuleType::Filter:     return "Filter";
        case ModuleType::Distortion: return "Distortion";
        case ModuleType::Phaser:     return "Phaser";
        case ModuleType::Flanger:    return "Flanger";
        case ModuleType::Chorus:     return "Chorus";
        case ModuleType::Delay:      return "Delay";
        case ModuleType::Reverb:     return "Reverb";
        case ModuleType::Resonator:  return "Resonator";
        case ModuleType::Particle:   return "Particle";
        case ModuleType::Pitch:      return "Pitch";
        case ModuleType::Pan:        return "Pan";
    }
    return "Empty";
}

ModuleType moduleTypeFromName (const juce::String& n)
{
    for (const auto& m : kModuleDefs)
        if (n.equalsIgnoreCase (m.name))
            return m.type;
    return ModuleType::Empty;
}

//==============================================================================
juce::String laneId (int lane1, const juce::String& suffix) { return "ml" + juce::String (lane1) + "_" + suffix; }
juce::String layerId (int layer1, const juce::String& suffix) { return "l" + juce::String (layer1) + "_" + suffix; }
juce::String slotId (int layer1, int slot1) { return "slot" + juce::String (layer1) + "_" + juce::String (slot1) + "_depth"; }

//==============================================================================
static const ParamDef kGlobals[kNumGlobalParams] = {
    { "mix",         "Master Mix",   kFloat,  0, 100, 100, 0, nullptr, true },
    { "output",      "Output",       kFloat, -24, 24, 0, 0, nullptr, true },
    { "bypass",      "Bypass",       kBool,  0, 1, 0, 0, nullptr, true },
    { "tempoSource", "Tempo Source", kChoice, 0, 1, 0, 0, "Host,Manual", false },
    { "bpm",         "BPM",          kFloat, 20, 300, 120, 120, nullptr, true },
    { "timeSigNum",  "Time Sig Num", kInt,   1, 16, 4, 0, nullptr, false },
    { "timeSigDen",  "Time Sig Den", kChoice, 0, 4, 2, 0, "1,2,4,8,16", false },
    { "quality",     "Quality",      kChoice, 0, 2, 1, 0, "Eco,Normal,High", false },
    { "shapeMode",   "Editor Mode",  kChoice, 0, 1, 0, 0, "Shape,Follow", false },
    { "snapX",       "Snap X",       kChoice, 0, 6, 3, 0, "Off,1/64,1/32,1/16,1/8,1/4,1/2", false },
    { "snapY",       "Snap Y",       kChoice, 0, 3, 2, 0, "Off,0.05,0.10,0.25", false },
    { "macro1",      "Macro 1",      kFloat, 0, 1, 0, 0, nullptr, true },
    { "macro2",      "Macro 2",      kFloat, 0, 1, 0, 0, nullptr, true },
    { "macro3",      "Macro 3",      kFloat, 0, 1, 0, 0, nullptr, true },
    { "macro4",      "Macro 4",      kFloat, 0, 1, 0, 0, nullptr, true },
};

static const ParamDef kSidechain[kNumSidechainParams] = {
    { "source",      "Source",      kChoice, 0, 1, 0, 0, "External,Self", false },
    { "listen",      "Listen",      kBool,  0, 1, 0, 0, nullptr, false },
    { "inputGain",   "Input Gain",  kFloat, -24, 24, 0, 0, nullptr, true },
    { "hpFreq",      "HP Freq",     kFloat, 20, 500, 20, 20, nullptr, true },
    { "hpSlope",     "HP Slope",    kChoice, 0, 2, 1, 0, "12 dB,24 dB,48 dB", true },
    { "band",        "Band Select", kChoice, 0, 3, 0, 0, "Broadband,Low,Mid,High", true },
    { "lowOn",       "Low Band",    kBool,  0, 1, 0, 0, nullptr, true },
    { "lowGain",     "Low Gain",    kFloat, -24, 24, 0, 0, nullptr, true },
    { "midOn",       "Mid Band",    kBool,  0, 1, 0, 0, nullptr, true },
    { "midGain",     "Mid Gain",    kFloat, -24, 24, 0, 0, nullptr, true },
    { "highOn",      "High Band",   kBool,  0, 1, 0, 0, nullptr, true },
    { "highGain",    "High Gain",   kFloat, -24, 24, 0, 0, nullptr, true },
    { "trigger",     "Trigger",     kChoice, 0, 3, 0, 0, "Peak,Transient,Gate,Follow", true },
    { "sensitivity", "Sensitivity", kFloat, -24, 24, 0, 0, nullptr, true },
    { "threshold",   "Threshold",   kFloat, -60, 0, -30, 0, nullptr, true },
    { "attack",      "Attack",      kFloat, 0.1f, 100, 1, 1, nullptr, true },
    { "release",     "Release",     kFloat, 1, 2000, 120, 120, nullptr, true },
    { "hysteresis",  "Hysteresis",  kFloat, 0, 6, 3, 0, nullptr, true },
    { "refractory",  "Refractory",  kFloat, 20, 500, 40, 40, nullptr, true },
};

static const ParamDef kLaneParams[kNumLaneParams] = {
    { "enabled",   "Lane On",   kBool,  0, 1, 0, 0, nullptr, true },
    { "steps",     "Steps",     kInt,   1, 32, 16, 0, nullptr, true },
    { "grid",      "Grid",      kChoice, 0, 12, 4, 0, "1/1,1/2,1/4,1/8,1/16,1/32,1/4.,1/8.,1/16.,1/4T,1/8T,1/16T,1/32T", true },
    { "rate",      "Rate",      kFloat, 0.25f, 4, 1, 1, nullptr, true },
    { "swing",     "Swing",     kFloat, 0, 100, 0, 0, nullptr, true },
    { "direction", "Direction", kChoice, 0, 3, 0, 0, "Forward,Reverse,Ping-Pong,Random", true },
    { "retrigger", "Retrigger", kChoice, 0, 4, 0, 0, "Transport,Note,Sidechain,Manual,Free", true },
    { "smooth",    "Smoothing", kFloat, 0, 200, 5, 5, nullptr, true },
    { "polarity",  "Polarity",  kChoice, 0, 1, 0, 0, "Unipolar,Bipolar", true },
    { "phase",     "Phase",     kFloat, 0, 360, 0, 0, nullptr, true },
    { "level",     "Lane Level", kFloat, 0, 100, 100, 0, nullptr, true },
};

static const ParamDef kLayerCommon[kNumLayerCommon] = {
    { "type",        "Module",       kChoice, 0, 12, 0, 0, "Empty,Volume,Filter,Distortion,Phaser,Flanger,Chorus,Delay,Reverb,Resonator,Particle,Pitch,Pan", false },
    { "enabled",     "Layer On",     kBool,  0, 1, 1, 0, nullptr, true },
    { "mix",         "Mix",          kFloat, 0, 100, 100, 0, nullptr, true },
    { "gain",        "Gain",         kFloat, -24, 12, 0, 0, nullptr, true },
    { "pan",         "Pan",          kFloat, -100, 100, 0, 0, nullptr, true },
    { "width",       "Width",        kFloat, 0, 200, 100, 0, nullptr, true },
    { "phaseInvert", "Phase Invert", kBool,  0, 1, 0, 0, nullptr, true },
};

//==============================================================================
static juce::String unitFor (const juce::String& id)
{
    const auto suffix = id.fromLastOccurrenceOf ("_", false, false);

    if (id.startsWith ("g_"))
        return suffix == "mix" ? "%" : suffix == "output" ? "dB" : suffix == "bpm" ? "" : "";

    if (id.startsWith ("sc_"))
    {
        if (suffix == "hpFreq") return "Hz";
        if (suffix == "attack" || suffix == "release" || suffix == "refractory") return "ms";
        if (suffix == "inputGain" || suffix.endsWith ("Gain") || suffix == "sensitivity"
            || suffix == "threshold" || suffix == "hysteresis") return "dB";
        return "";
    }

    if (id.startsWith ("ml"))
    {
        if (suffix == "rate") return "x";
        if (suffix == "swing" || suffix == "level") return "%";
        if (suffix == "smooth") return "ms";
        if (suffix == "phase") return "deg";
        return "";
    }

    if (id.startsWith ("l"))
    {
        if (id.contains ("_vol_"))
            return suffix == "depth" || suffix == "floor" ? "dB" : suffix == "panFollow" ? "%" : "";
        if (id.contains ("_flt_"))
            return suffix == "cutoff" ? "Hz" : suffix == "res" || suffix == "keytrack" ? "%"
                 : suffix == "drive" ? "dB" : "";
        if (id.contains ("_dst_"))
            return suffix == "drive" || suffix == "outTrim" ? "dB" : suffix == "bias" ? ""
                 : suffix == "tone" ? "%" : suffix == "bits" ? "bit" : suffix == "downsample" ? "x" : "";
        if (id.contains ("_phs_"))
            return suffix == "center" ? "Hz" : suffix == "rate" ? "Hz"
                 : suffix == "spread" ? "deg" : "%";
        if (id.contains ("_flg_"))
            return suffix == "delay" ? "ms" : suffix == "rate" ? "Hz"
                 : suffix == "spread" ? "deg" : "%";
        if (id.contains ("_cho_"))
            return suffix == "delay" ? "ms" : suffix == "rate" ? "Hz"
                 : suffix == "spread" ? "deg" : "%";
        if (id.contains ("_dly_"))
            return suffix == "time" ? "ms" : suffix == "modRate" ? "Hz"
                 : suffix == "lowCut" || suffix == "highCut" ? "Hz" : "%";
        if (id.contains ("_rev_"))
            return suffix == "decay" ? "s" : suffix == "predelay" ? "ms"
                 : suffix == "lowCut" || suffix == "highCut" ? "Hz" : "%";
        if (id.contains ("_res_"))
            return suffix == "decay" ? "ms" : suffix == "root" ? "" : "%";
        if (id.contains ("_prt_"))
            return suffix == "size" ? "ms" : suffix == "density" ? "g/s"
                 : suffix == "pitch" ? "st" : "%";
        if (id.contains ("_ptc_"))
            return suffix == "semitones" ? "st" : suffix == "window" ? "ms" : "%";
        if (id.contains ("_pan_"))
            return "%";
        if (suffix == "mix" || suffix == "width") return "%";
        if (suffix == "gain") return "dB";
        return "";
    }

    return "";
}

static juce::String formatParamValue (const juce::String& id, float v)
{
    const auto unit = unitFor (id);
    int decimals = 0;

    if (unit == "dB" || unit == "st") decimals = 1;
    else if (unit == "Hz" || unit == "ms") decimals = v < 10.0f ? 2 : (v < 100.0f ? 1 : 0);
    else if (unit == "s") decimals = 2;
    else if (unit == "x" || unit == "g/s") decimals = 2;
    else if (unit == "deg" || unit == "bit" || unit == "%") decimals = 0;
    else decimals = std::abs (v) < 10.0f ? 2 : 0;

    auto s = juce::String (v, decimals);
    if (unit.isNotEmpty())
        s << " " << unit;
    return s;
}

//==============================================================================
static void addParam (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& out,
                      const juce::String& id, const juce::String& name,
                      const ParamDef& d, bool automatableOverride)
{
    const juce::ParameterID pid { id, 1 };
    const bool aut = automatableOverride && d.automatable;
    auto attrs = juce::AudioParameterFloatAttributes()
                    .withAutomatable (aut)
                    .withStringFromValueFunction ([id] (float v, int) { return formatParamValue (id, v); });

    switch (d.type)
    {
        case kFloat:
        {
            juce::NormalisableRange<float> r (d.min, d.max);
            if (d.centre > d.min && d.centre < d.max)
                r.setSkewForCentre (d.centre);
            out.push_back (std::make_unique<juce::AudioParameterFloat> (pid, name, r, d.def, attrs));
            break;
        }
        case kInt:
            out.push_back (std::make_unique<juce::AudioParameterInt> (pid, name,
                            (int) d.min, (int) d.max, (int) d.def));
            break;
        case kChoice:
        {
            juce::StringArray a;
            a.addTokens (juce::String (d.choices), ",", "");
            out.push_back (std::make_unique<juce::AudioParameterChoice> (pid, name, a, (int) d.def));
            break;
        }
        case kBool:
            out.push_back (std::make_unique<juce::AudioParameterBool> (pid, name, d.def > 0.5f));
            break;
        default:
            break;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.reserve (882);

    for (int i = 0; i < kNumGlobalParams; ++i)
        addParam (p, juce::String ("g_") + kGlobals[i].suffix, kGlobals[i].name, kGlobals[i], true);

    for (int i = 0; i < kNumSidechainParams; ++i)
        addParam (p, juce::String ("sc_") + kSidechain[i].suffix, kSidechain[i].name, kSidechain[i], true);

    for (int n = 1; n <= kNumLanes; ++n)
        for (int i = 0; i < kNumLaneParams; ++i)
            addParam (p, laneId (n, kLaneParams[i].suffix),
                      "Lane " + juce::String (n) + " " + kLaneParams[i].name,
                      kLaneParams[i], true);

    for (int n = 1; n <= kNumLayers; ++n)
    {
        for (int i = 0; i < kNumLayerCommon; ++i)
            addParam (p, layerId (n, kLayerCommon[i].suffix),
                      "L" + juce::String (n) + " " + kLayerCommon[i].name,
                      kLayerCommon[i], true);

        for (const auto& m : kModuleDefs)
            for (int i = 0; i < m.count; ++i)
                addParam (p, layerId (n, juce::String (m.prefix) + "_" + m.params[i].suffix),
                          "L" + juce::String (n) + " " + m.name + " " + m.params[i].name,
                          m.params[i], true);

        for (int s = 1; s <= kModSlots; ++s)
        {
            const ParamDef d { "depth", "Mod Depth", kFloat, -100, 100, 0, 0, nullptr, true };
            addParam (p, slotId (n, s), "L" + juce::String (n) + " Slot " + juce::String (s) + " Depth", d, true);
        }
    }

    return { p.begin(), p.end() };
}

//==============================================================================
void ParamHandles::build (juce::AudioProcessorValueTreeState& apvts)
{
    auto get = [&apvts] (const juce::String& id) { return apvts.getRawParameterValue (id); };

    for (int i = 0; i < kNumGlobalParams; ++i)
        g[(size_t) i] = get (juce::String ("g_") + kGlobals[i].suffix);

    for (int i = 0; i < kNumSidechainParams; ++i)
        sc[(size_t) i] = get (juce::String ("sc_") + kSidechain[i].suffix);

    for (int n = 0; n < kNumLanes; ++n)
        for (int i = 0; i < kNumLaneParams; ++i)
            lane[(size_t) n][(size_t) i] = get (laneId (n + 1, kLaneParams[i].suffix));

    for (int n = 0; n < kNumLayers; ++n)
    {
        auto& L = layers[(size_t) n];
        L.type        = get (layerId (n + 1, "type"));
        L.enabled     = get (layerId (n + 1, "enabled"));
        L.mix         = get (layerId (n + 1, "mix"));
        L.gain        = get (layerId (n + 1, "gain"));
        L.pan         = get (layerId (n + 1, "pan"));
        L.width       = get (layerId (n + 1, "width"));
        L.phaseInvert = get (layerId (n + 1, "phaseInvert"));

        for (const auto& m : kModuleDefs)
            for (int i = 0; i < m.count; ++i)
                L.mod[(size_t) (moduleOffset (m.type) + i)] =
                    get (layerId (n + 1, juce::String (m.prefix) + "_" + m.params[i].suffix));

        for (int s = 0; s < kModSlots; ++s)
            L.slotDepth[(size_t) s] = get (slotId (n + 1, s + 1));
    }
}

//==============================================================================
void Shared::reset()
{
    for (int l = 0; l < kNumLanes; ++l)
    {
        for (int s = 0; s < kMaxSteps; ++s)
        {
            stepShape[(size_t) l][(size_t) s].store (s == 0 ? 0 : 0);
            stepLevel[(size_t) l][(size_t) s].store (1.0f);
            stepFlags[(size_t) l][(size_t) s].store (1);
            stepRatchet[(size_t) l][(size_t) s].store (1);
            stepProb[(size_t) l][(size_t) s].store (100.0f);
        }
        laneShapeDefault[(size_t) l].store (0);
        laneValue[(size_t) l].store (0.0f);
        laneColour[(size_t) l].store (0);
    }

    stepSelection.store (1u);
    themeAccent.store (0);

    for (int l = 0; l < kNumLayers; ++l)
        for (int s = 0; s < kModSlots; ++s)
        {
            slotSource[(size_t) l][(size_t) s].store (l);
            slotDest[(size_t) l][(size_t) s].store (-1);
            slotEnabled[(size_t) l][(size_t) s].store (0);
        }
}

} // namespace shiftr
