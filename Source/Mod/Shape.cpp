#include "Mod/Shape.h"

namespace shiftr
{

static inline float clamp01 (float v) { return juce::jlimit (0.0f, 1.0f, v); }

//==============================================================================
Shape::Shape()
{
    setDefaultRamp();
}

void Shape::setDefaultRamp()
{
    n = 2;
    nodes[0] = { 0.0f, 0.0f, 0.0f, (int) SegType::Linear };
    nodes[1] = { 1.0f, 1.0f, 0.0f, (int) SegType::Linear };
    name = "Ramp";
    bipolar = false;
}

void Shape::setDefaultSCurve()
{
    n = 3;
    nodes[0] = { 0.0f, 0.0f, 0.0f, (int) SegType::SCurve };
    nodes[1] = { 0.5f, 0.5f, 0.0f, (int) SegType::SCurve };
    nodes[2] = { 1.0f, 1.0f, 0.0f, (int) SegType::Linear };
    name = "S-Curve";
}

void Shape::clear()
{
    setDefaultRamp();
}

//==============================================================================
float Shape::evaluate (float u) const noexcept
{
    if (n < 2)
        return 0.0f;

    u = clamp01 (u);

    int i = 0;
    while (i < n - 2 && u > nodes[(size_t) (i + 1)].x)
        ++i;

    const auto& a = nodes[(size_t) i];
    const auto& b = nodes[(size_t) (i + 1)];

    const float span = b.x - a.x;
    if (span <= 1.0e-7f)
        return clamp01 (b.y);

    const float t = clamp01 ((u - a.x) / span);
    float y = a.y;

    switch ((SegType) a.type)
    {
        case SegType::Linear:
            y = a.y + (b.y - a.y) * t;
            break;

        case SegType::Hold:
            y = (t < 0.999f) ? a.y : b.y;
            break;

        case SegType::Curve:
        {
            const float e = std::pow (2.0f, 3.0f * juce::jlimit (-1.0f, 1.0f, a.tension));
            y = a.y + (b.y - a.y) * std::pow (t, e);
            break;
        }

        case SegType::SCurve:
        {
            const float sharp = 1.0f + a.tension * 0.9f;
            float s = t * t * (3.0f - 2.0f * t);
            s = juce::jlimit (0.0f, 1.0f, s * sharp);
            y = a.y + (b.y - a.y) * s;
            break;
        }

        case SegType::Expo:
        {
            const float k = 3.0f + a.tension * 6.0f;
            const float num = 1.0f - std::pow (2.0f, -k * t);
            const float den = 1.0f - std::pow (2.0f, -k);
            y = a.y + (b.y - a.y) * (den > 1.0e-6f ? num / den : t);
            break;
        }

        case SegType::Bezier:
        {
            const float h = juce::jlimit (-0.4f, 0.4f, a.tension) * span;
            const float x1 = a.x + span / 3.0f, y1 = a.y + h;
            const float x2 = a.x + 2.0f * span / 3.0f, y2 = b.y - h;
            // solve x(t) for the segment's local t by bisection (fast: 8 iters)
            float lo = 0.0f, hi = 1.0f, tt = t;
            const float target = a.x + t * span;
            for (int k = 0; k < 8; ++k)
            {
                tt = 0.5f * (lo + hi);
                const float mt = 1.0f - tt;
                const float x = mt * mt * mt * a.x + 3.0f * mt * mt * tt * x1
                              + 3.0f * mt * tt * tt * x2 + tt * tt * tt * b.x;
                if (x < target) lo = tt; else hi = tt;
            }
            const float mt = 1.0f - tt;
            y = mt * mt * mt * a.y + 3.0f * mt * mt * tt * y1
              + 3.0f * mt * tt * tt * y2 + tt * tt * tt * b.y;
            break;
        }

        case SegType::Noise:
        {
            auto hash = [i] (int k)
            {
                juce::uint32 x = (juce::uint32) (i * 374761393u + k * 668265263u);
                x = (x ^ (x >> 13)) * 1274126177u;
                return (float) ((x ^ (x >> 16)) & 0xffff) / 65535.0f;
            };
            const float rough = juce::jlimit (0.0f, 1.0f, 0.15f + a.tension * 0.5f);
            const float steps = 8.0f;
            const float sx = t * steps;
            const int   si = (int) sx;
            const float sf = sx - (float) si;
            const float n0 = hash (si), n1 = hash (si + 1);
            const float noise = n0 + (n1 - n0) * sf;
            const float env = std::sin (juce::MathConstants<float>::pi * t);
            y = a.y + (b.y - a.y) * t + (noise - 0.5f) * rough * env;
            break;
        }
    }

    return clamp01 (y);
}

//==============================================================================
int Shape::addNode (float x, float y)
{
    if (n >= kMaxNodes)
        return -1;

    int idx = 0;
    while (idx < n && nodes[(size_t) idx].x < x)
        ++idx;

    for (int i = n; i > idx; --i)
        nodes[(size_t) i] = nodes[(size_t) (i - 1)];

    nodes[(size_t) idx] = { clamp01 (x), clamp01 (y), 0.0f, (int) SegType::Linear };
    ++n;

    if (idx == 0) { nodes[0].x = 0.0f; }
    if (idx == n - 1) { nodes[(size_t) idx].x = 1.0f; }

    sortAndConstrain();
    return idx;
}

void Shape::removeNode (int index)
{
    if (n <= 2 || index <= 0 || index >= n - 1)
        return;

    for (int i = index; i < n - 1; ++i)
        nodes[(size_t) i] = nodes[(size_t) (i + 1)];

    --n;
    sortAndConstrain();
}

void Shape::moveNode (int index, float x, float y)
{
    if (index < 0 || index >= n)
        return;

    if (index == 0)          x = 0.0f;
    else if (index == n - 1) x = 1.0f;
    else
    {
        const float lo = nodes[(size_t) (index - 1)].x + 0.001f;
        const float hi = nodes[(size_t) (index + 1)].x - 0.001f;
        x = juce::jlimit (lo, hi, x);
    }

    nodes[(size_t) index].x = clamp01 (x);
    nodes[(size_t) index].y = clamp01 (y);
}

void Shape::setNodeType (int index, SegType t)
{
    if (index >= 0 && index < n - 1)
        nodes[(size_t) index].type = (int) t;
}

void Shape::setTension (int index, float t)
{
    if (index >= 0 && index < n)
        nodes[(size_t) index].tension = juce::jlimit (-1.0f, 1.0f, t);
}

void Shape::sortAndConstrain()
{
    for (int i = 1; i < n; ++i)
        if (nodes[(size_t) i].x <= nodes[(size_t) (i - 1)].x)
            nodes[(size_t) i].x = juce::jmin (1.0f, nodes[(size_t) (i - 1)].x + 0.001f);

    nodes[0].x = 0.0f;
    nodes[(size_t) (n - 1)].x = 1.0f;
}

//==============================================================================
static const char* kDefaultShapeNames[] = {
    "Ramp", "S-Curve", "Gate", "Pulse", "Stutter", "Saw Up", "Saw Down",
    "Triplet Bounce", "Expo Rise", "Expo Fall", "Random 01", "Random 02"
};

ShapeBank::ShapeBank()
{
    for (int i = 0; i < kNumShapes; ++i)
    {
        active[(size_t) i].store (0);
        ack[(size_t) i].store (0);
        dirty[(size_t) i].store (false);
    }
    reset();
}

void ShapeBank::reset()
{
    for (int i = 0; i < kNumShapes; ++i)
    {
        auto& s = shapes[(size_t) i];
        switch (i)
        {
            case 0: s.setDefaultRamp(); s.name = "Ramp"; break;
            case 1: s.setDefaultSCurve(); break;
            case 2:
                s.n = 2; s.nodes[0] = { 0.0f, 0.0f, 0.0f, (int) SegType::Hold };
                s.nodes[1] = { 1.0f, 1.0f, 0.0f, (int) SegType::Linear }; s.name = "Gate"; break;
            case 3:
                s.n = 3; s.nodes[0] = { 0.0f, 0.0f, 0.6f, (int) SegType::Curve };
                s.nodes[1] = { 0.35f, 1.0f, 0.6f, (int) SegType::Curve };
                s.nodes[2] = { 1.0f, 0.0f, 0.0f, (int) SegType::Linear }; s.name = "Pulse"; break;
            case 4:
                s.n = 4; s.nodes[0] = { 0.0f, 1.0f, 0.0f, (int) SegType::Curve };
                s.nodes[1] = { 0.25f, 0.0f, 0.0f, (int) SegType::Hold };
                s.nodes[2] = { 0.5f, 1.0f, 0.0f, (int) SegType::Curve };
                s.nodes[3] = { 1.0f, 0.0f, 0.0f, (int) SegType::Linear }; s.name = "Stutter"; break;
            case 5:
                s.n = 2; s.nodes[0] = { 0.0f, 1.0f, 0.0f, (int) SegType::Curve };
                s.nodes[1] = { 1.0f, 0.0f, 0.0f, (int) SegType::Linear }; s.name = "Saw Down"; break;
            case 6:
                s.n = 2; s.nodes[0] = { 0.0f, 0.0f, 0.0f, (int) SegType::Curve };
                s.nodes[1] = { 1.0f, 1.0f, 0.0f, (int) SegType::Linear }; s.name = "Saw Up"; break;
            case 7:
                s.n = 5; s.nodes[0] = { 0.0f, 1.0f, 0.0f, (int) SegType::SCurve };
                s.nodes[1] = { 0.25f, 0.3f, 0.0f, (int) SegType::SCurve };
                s.nodes[2] = { 0.5f, 1.0f, 0.0f, (int) SegType::SCurve };
                s.nodes[3] = { 0.75f, 0.3f, 0.0f, (int) SegType::SCurve };
                s.nodes[4] = { 1.0f, 1.0f, 0.0f, (int) SegType::Linear };
                s.name = "Triplet Bounce"; break;
            case 8:
                s.n = 2; s.nodes[0] = { 0.0f, 0.0f, -0.6f, (int) SegType::Expo };
                s.nodes[1] = { 1.0f, 1.0f, 0.0f, (int) SegType::Linear }; s.name = "Expo Rise"; break;
            case 9:
                s.n = 2; s.nodes[0] = { 0.0f, 1.0f, -0.6f, (int) SegType::Expo };
                s.nodes[1] = { 1.0f, 0.0f, 0.0f, (int) SegType::Linear }; s.name = "Expo Fall"; break;
            case 10:
            case 11:
            {
                s.n = 9;
                s.name = i == 10 ? "Random 01" : "Random 02";
                juce::Random r (i * 977);
                s.nodes[0] = { 0.0f, 0.5f, 0.0f, (int) SegType::SCurve };
                for (int k = 1; k < 8; ++k)
                    s.nodes[(size_t) k] = { k / 8.0f, r.nextFloat(), 0.0f, (int) SegType::SCurve };
                s.nodes[8] = { 1.0f, 0.5f, 0.0f, (int) SegType::Linear };
                break;
            }
            default:
                s.setDefaultRamp();
                s.name = "Shape " + juce::String (i + 1);
                break;
        }
        (void) kDefaultShapeNames;
    }

    renderAll();
}

void ShapeBank::render (int index)
{
    if (index < 0 || index >= kNumShapes)
        return;

    if (ack[(size_t) index].load (std::memory_order_relaxed)
        != active[(size_t) index].load (std::memory_order_relaxed))
    {
        dirty[(size_t) index].store (true);
        return;
    }

    const int target = 1 - active[(size_t) index].load (std::memory_order_relaxed);
    renderInto (index, target);
    active[(size_t) index].store (target, std::memory_order_release);
}

void ShapeBank::renderInto (int index, int buffer)
{
    auto& s = shapes[(size_t) index];
    auto& l = luts[(size_t) index][(size_t) buffer];
    for (int i = 0; i < kLutSize; ++i)
        l.v[(size_t) i] = s.evaluate ((float) i / (float) (kLutSize - 1));
}

void ShapeBank::pump()
{
    for (int i = 0; i < kNumShapes; ++i)
        if (dirty[(size_t) i].load (std::memory_order_relaxed))
        {
            dirty[(size_t) i].store (false);
            render (i);
        }
}

void ShapeBank::renderAll()
{
    for (int i = 0; i < kNumShapes; ++i)
    {
        dirty[(size_t) i].store (false);
        const int target = 1 - active[(size_t) i].load (std::memory_order_relaxed);
        renderInto (i, target);
        active[(size_t) i].store (target, std::memory_order_release);
        ack[(size_t) i].store (target, std::memory_order_relaxed);
    }
}

} // namespace shiftr
