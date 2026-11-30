#include "Plugin/PluginProcessor.h"

using namespace shiftr;

//==============================================================================
void ShiftrProcessor::saveStateToTree (juce::ValueTree& root)
{
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("format", "acna.shiftr", nullptr);

    auto params = apvts.copyState();   // type is already "PARAMETERS"
    root.appendChild (params, nullptr);

    juce::ValueTree shapes ("SHAPES");
    for (int i = 0; i < kNumShapes; ++i)
    {
        const auto& s = bank.shape (i);
        juce::ValueTree sh ("SHAPE");
        sh.setProperty ("index", i, nullptr);
        sh.setProperty ("name", s.name, nullptr);
        sh.setProperty ("bipolar", s.bipolar, nullptr);

        for (int k = 0; k < s.getNumNodes(); ++k)
        {
            const auto& nd = s.getNode (k);
            juce::ValueTree node ("NODE");
            node.setProperty ("x", nd.x, nullptr);
            node.setProperty ("y", nd.y, nullptr);
            node.setProperty ("type", nd.type, nullptr);
            node.setProperty ("tension", nd.tension, nullptr);
            sh.appendChild (node, nullptr);
        }
        shapes.appendChild (sh, nullptr);
    }
    root.appendChild (shapes, nullptr);

    juce::ValueTree lanes ("LANES");
    for (int l = 0; l < kNumLanes; ++l)
    {
        juce::ValueTree lane ("LANE");
        lane.setProperty ("index", l, nullptr);

        for (int s = 0; s < kMaxSteps; ++s)
        {
            juce::ValueTree step ("STEP");
            step.setProperty ("index", s, nullptr);
            step.setProperty ("shape", shared.stepShape[(size_t) l][(size_t) s].load(), nullptr);
            step.setProperty ("level", shared.stepLevel[(size_t) l][(size_t) s].load(), nullptr);
            step.setProperty ("flags", shared.stepFlags[(size_t) l][(size_t) s].load(), nullptr);
            step.setProperty ("ratchet", shared.stepRatchet[(size_t) l][(size_t) s].load(), nullptr);
            step.setProperty ("prob", shared.stepProb[(size_t) l][(size_t) s].load(), nullptr);
            lane.appendChild (step, nullptr);
        }
        lanes.appendChild (lane, nullptr);
    }
    root.appendChild (lanes, nullptr);

    juce::ValueTree routing ("ROUTING");
    for (int l = 0; l < kNumLayers; ++l)
    {
        juce::ValueTree layer ("LAYER");
        layer.setProperty ("index", l, nullptr);

        for (int s = 0; s < kModSlots; ++s)
        {
            juce::ValueTree slot ("SLOT");
            slot.setProperty ("index", s, nullptr);
            slot.setProperty ("src", shared.slotSource[(size_t) l][(size_t) s].load(), nullptr);
            slot.setProperty ("dst", shared.slotDest[(size_t) l][(size_t) s].load(), nullptr);
            slot.setProperty ("on", shared.slotEnabled[(size_t) l][(size_t) s].load(), nullptr);
            layer.appendChild (slot, nullptr);
        }
        routing.appendChild (layer, nullptr);
    }
    root.appendChild (routing, nullptr);

    juce::ValueTree ui ("UI");
    ui.setProperty ("selectedLayer", shared.selectedLayer.load(), nullptr);
    ui.setProperty ("selectedLane", shared.selectedLane.load(), nullptr);
    ui.setProperty ("selectedStep", shared.selectedStep.load(), nullptr);
    ui.setProperty ("patch", currentPatch, nullptr);
    ui.setProperty ("accent", shared.themeAccent.load(), nullptr);

    for (int l = 0; l < kNumLanes; ++l)
        ui.setProperty ("laneColour" + juce::String (l), (int) shared.laneColour[(size_t) l].load(), nullptr);

    root.appendChild (ui, nullptr);
}

//==============================================================================
void ShiftrProcessor::loadStateFromTree (const juce::ValueTree& root)
{
    if (auto params = root.getChildWithName ("PARAMETERS"); params.isValid())
        apvts.replaceState (params.createCopy());

    if (auto shapes = root.getChildWithName ("SHAPES"); shapes.isValid())
    {
        for (int i = 0; i < shapes.getNumChildren(); ++i)
        {
            auto sh = shapes.getChild (i);
            const int idx = (int) sh.getProperty ("index", -1);
            if (idx < 0 || idx >= kNumShapes)
                continue;

            auto& s = bank.shape (idx);
            s.name = sh.getProperty ("name", "Shape").toString();
            s.bipolar = (bool) sh.getProperty ("bipolar", false);
            s.n = 0;

            for (int k = 0; k < sh.getNumChildren() && s.n < kMaxNodes; ++k)
            {
                auto node = sh.getChild (k);
                s.nodes[(size_t) s.n++] = {
                    (float) node.getProperty ("x", 0.0f),
                    (float) node.getProperty ("y", 0.0f),
                    (float) node.getProperty ("tension", 0.0f),
                    (int)   node.getProperty ("type", 0)
                };
            }

            if (s.n < 2)
                s.setDefaultRamp();
        }
        bank.renderAll();
    }

    if (auto lanes = root.getChildWithName ("LANES"); lanes.isValid())
    {
        for (int i = 0; i < lanes.getNumChildren(); ++i)
        {
            auto lane = lanes.getChild (i);
            const int li = (int) lane.getProperty ("index", -1);
            if (li < 0 || li >= kNumLanes)
                continue;

            for (int k = 0; k < lane.getNumChildren(); ++k)
            {
                auto step = lane.getChild (k);
                const int si = (int) step.getProperty ("index", -1);
                if (si < 0 || si >= kMaxSteps)
                    continue;

                shared.stepShape[(size_t) li][(size_t) si].store ((int) step.getProperty ("shape", 0));
                shared.stepLevel[(size_t) li][(size_t) si].store ((float) step.getProperty ("level", 1.0f));
                shared.stepFlags[(size_t) li][(size_t) si].store ((int) step.getProperty ("flags", 1));
                shared.stepRatchet[(size_t) li][(size_t) si].store ((int) step.getProperty ("ratchet", 1));
                shared.stepProb[(size_t) li][(size_t) si].store ((float) step.getProperty ("prob", 100.0f));
            }
        }
    }

    if (auto routing = root.getChildWithName ("ROUTING"); routing.isValid())
    {
        for (int i = 0; i < routing.getNumChildren(); ++i)
        {
            auto layer = routing.getChild (i);
            const int li = (int) layer.getProperty ("index", -1);
            if (li < 0 || li >= kNumLayers)
                continue;

            for (int k = 0; k < layer.getNumChildren(); ++k)
            {
                auto slot = layer.getChild (k);
                const int si = (int) slot.getProperty ("index", -1);
                if (si < 0 || si >= kModSlots)
                    continue;

                shared.slotSource[(size_t) li][(size_t) si].store ((int) slot.getProperty ("src", 0));
                shared.slotDest[(size_t) li][(size_t) si].store ((int) slot.getProperty ("dst", -1));
                shared.slotEnabled[(size_t) li][(size_t) si].store ((int) slot.getProperty ("on", 0));
            }
        }
    }

    if (auto ui = root.getChildWithName ("UI"); ui.isValid())
    {
        shared.selectedLayer.store ((int) ui.getProperty ("selectedLayer", 0));
        shared.selectedLane.store ((int) ui.getProperty ("selectedLane", 0));
        shared.selectedStep.store ((int) ui.getProperty ("selectedStep", 0));
        shared.stepSelection.store (1u << juce::jlimit (0, 31, (int) ui.getProperty ("selectedStep", 0)));
        currentPatch = (int) ui.getProperty ("patch", 0);

        shared.themeAccent.store ((int) ui.getProperty ("accent", 0));

        for (int l = 0; l < kNumLanes; ++l)
            shared.laneColour[(size_t) l].store ((juce::uint32) (int) ui.getProperty ("laneColour" + juce::String (l), 0));
    }

    // Module type may have changed: re-prime the DSP chain.
    layers.reset();
}
