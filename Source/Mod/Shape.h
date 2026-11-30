#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include "Core/Params.h"

namespace shiftr
{

//==============================================================================
enum class SegType : int { Linear = 0, Hold, Curve, SCurve, Expo, Bezier, Noise };

struct ShapeNode
{
    float x = 0.0f, y = 0.0f, tension = 0.0f;
    int   type = (int) SegType::Linear;
};

//==============================================================================
/** A modulation curve: ordered nodes over u in [0,1], value in [0,1].

    Evaluated analytically on the message thread; the audio thread reads a
    pre-rendered LUT from ShapeBank.
*/
class Shape
{
public:
    Shape();

    void  setDefaultRamp();
    void  setDefaultSCurve();
    void  clear();

    int   getNumNodes() const noexcept { return n; }
    const ShapeNode& getNode (int i) const noexcept { return nodes[(size_t) i]; }
    ShapeNode&       getNodeRef (int i) noexcept { return nodes[(size_t) i]; }

    float evaluate (float u) const noexcept;

    int   addNode (float x, float y);              // returns index, -1 if full
    void  removeNode (int index);
    void  moveNode (int index, float x, float y);   // clamps between neighbours
    void  setNodeType (int index, SegType t);
    void  setTension (int index, float t);

    juce::String name { "Shape" };
    bool         bipolar = false;

    std::array<ShapeNode, kMaxNodes> nodes {};
    int n = 0;

private:
    void sortAndConstrain();
};

//==============================================================================
/** 64 shapes, each with a double-buffered 1024-point LUT.

    The audio thread only ever reads `lut()`, which loads the active buffer index
    once per block. The message thread renders into the inactive buffer and flips.
    A flip is only issued once the audio thread has acknowledged the previous one,
    so the audio thread can never read a buffer being written.
*/
class ShapeBank
{
public:
    ShapeBank();

    void reset();

    // --- message thread ---
    Shape&       shape (int index)       { return shapes[(size_t) index]; }
    const Shape& shape (int index) const { return shapes[(size_t) index]; }

    /** Re-renders one shape's LUT if safe; otherwise marks it dirty for pump(). */
    void render (int index);
    void pump();                       // call from UI timer
    void renderAll();

    // --- audio thread ---
    const float* lut (int index) const noexcept
    {
        return luts[(size_t) index][(size_t) active[(size_t) index].load (std::memory_order_relaxed)].v.data();
    }
    void acknowledge() noexcept
    {
        for (int i = 0; i < kNumShapes; ++i)
            ack[(size_t) i].store (active[(size_t) i].load (std::memory_order_relaxed),
                                  std::memory_order_relaxed);
    }

    static float sampleLut (const float* lut, float u) noexcept
    {
        const float x = juce::jlimit (0.0f, 0.9999f, u) * (float) (kLutSize - 1);
        const int   i = (int) x;
        const float f = x - (float) i;
        return lut[i] + (lut[i + 1] - lut[i]) * f;
    }

private:
    struct Lut { std::array<float, kLutSize> v {}; };

    std::array<Shape, kNumShapes> shapes;
    std::array<std::array<Lut, 2>, kNumShapes> luts;
    std::array<std::atomic<int>, kNumShapes> active {};
    std::array<std::atomic<int>, kNumShapes> ack {};
    std::array<std::atomic<bool>, kNumShapes> dirty {};

    void renderInto (int index, int buffer);
};

} // namespace shiftr
