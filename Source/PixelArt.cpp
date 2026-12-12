#include "PixelArt.h"

#include <cmath>

namespace pixel
{
namespace
{
const juce::String& resolvedMonoName()
{
    static const juce::String name = []
    {
        const auto installed = juce::Font::findAllTypefaceNames();
        for (const char* candidate : { "Cascadia Mono", "JetBrains Mono", "Consolas", "Lucida Console" })
            if (installed.contains (candidate))
                return juce::String (candidate);
        return juce::Font::getDefaultMonospacedFontName();
    }();
    return name;
}

const juce::String& resolvedSansName()
{
    static const juce::String name = []
    {
        const auto installed = juce::Font::findAllTypefaceNames();
        for (const char* candidate : { "Inter", "Segoe UI Variable Text", "Segoe UI", "Arial" })
            if (installed.contains (candidate))
                return juce::String (candidate);
        return juce::Font::getDefaultSansSerifFontName();
    }();
    return name;
}

// 14x10 pixel slime mascot bitmap:
// '#' = body, 'h' = shine, 'o' = eyes, 'm' = mouth
constexpr const char* kBlobSprite[10] = {
    "....######....",
    "..##########..",
    ".#hh#########.",
    ".#h##########.",
    "###oo####oo###",
    "###oo####oo###",
    "######mm######",
    "##############",
    "##############",
    ".############."
};

float smoothstep (float a, float b, float x)
{
    const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

float lerp (float a, float b, float t) { return a + (b - a) * t; }
} // namespace

// =============================================================================
juce::Font monoFont (float heightPx, bool bold)
{
    return juce::Font (juce::FontOptions (resolvedMonoName(), heightPx, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font sansFont (float heightPx, bool bold)
{
    return juce::Font (juce::FontOptions (resolvedSansName(), heightPx, bold ? juce::Font::bold : juce::Font::plain));
}

// =============================================================================
void drawPixelCross (juce::Graphics& g, int cx, int cy, int s, juce::Colour colour, float alpha)
{
    const float half = s * 0.5f;
    const int x0 = juce::roundToInt (cx - half);
    const int y0 = juce::roundToInt (cy - half);

    // Subtle crimson phosphor halo behind the cross
    g.setColour (colour.withAlpha (0.28f * alpha));
    g.fillEllipse ((float) (cx - s * 2), (float) (cy - s * 2), (float) (s * 4), (float) (s * 4));

    g.setColour (colour.withAlpha (alpha));
    g.fillRect (x0, y0, s, s);         // centre
    g.fillRect (x0 - s, y0, s, s);     // left
    g.fillRect (x0 + s, y0, s, s);     // right
    g.fillRect (x0, y0 - s, s, s);     // top
    g.fillRect (x0, y0 + s, s, s);     // bottom
}

void drawTerminalDots (juce::Graphics& g, int x, int centreY, bool active)
{
    constexpr int dot = 6;
    constexpr int gap = 4;
    const int y = centreY - dot / 2;

    if (active)
    {
        g.setColour (palette::redBright.withAlpha (0.35f));
        g.fillRect (x - 2, y - 2, dot + 4, dot + 4);
        g.setColour (palette::redBright);
    }
    else
    {
        g.setColour (palette::lineStrong);
    }
    g.fillRect (x, y, dot, dot);

    g.setColour (palette::lineStrong);
    g.fillRect (x + (dot + gap), y, dot, dot);
    g.fillRect (x + 2 * (dot + gap), y, dot, dot);
}

void drawPixelChevron (juce::Graphics& g, int x, int centreY, int s, juce::Colour colour)
{
    // 3x5 crisp pixel '>' prompt glyph
    const int top = centreY - (5 * s) / 2;
    g.setColour (colour);
    g.fillRect (x,         top,         s, s);
    g.fillRect (x + s,     top + s,     s, s);
    g.fillRect (x + 2 * s, top + 2 * s, s, s);
    g.fillRect (x + s,     top + 3 * s, s, s);
    g.fillRect (x,         top + 4 * s, s, s);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius,
                juce::Colour fill, juce::Colour border, bool topHighlight)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);

    if (topHighlight)
    {
        g.setColour (palette::white.withAlpha (0.035f));
        g.fillRect (r.getX() + radius, r.getY() + 1.0f, std::max (0.0f, r.getWidth() - 2.0f * radius), 1.0f);
    }

    g.setColour (border);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

void drawScanlines (juce::Graphics& g, juce::Rectangle<int> bounds, float alpha)
{
    g.setColour (palette::white.withAlpha (alpha));
    for (int y = bounds.getY(); y < bounds.getBottom(); y += 3)
        g.fillRect (bounds.getX(), y, bounds.getWidth(), 1);
}

void drawTerminalBadge (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text,
                        juce::Colour fill, juce::Colour border, juce::Colour textColour,
                        float fontHeight)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    g.setColour (textColour);
    g.setFont (monoFont (fontHeight, true));
    g.drawText (text, r.toNearestInt(), juce::Justification::centred, false);
}

void drawStatusSquare (juce::Graphics& g, int cx, int cy, juce::Colour colour,
                       bool pulsing, float pulsePhase01)
{
    if (pulsing)
    {
        // Expanding heartbeat ring (0..72% fade out)
        const float p = std::fmod (std::max (0.0f, pulsePhase01), 1.0f);
        if (p < 0.72f)
        {
            const float k = p / 0.72f;
            const float pad = 1.0f + k * 6.0f;
            const float a = (1.0f - k) * 0.55f;
            g.setColour (colour.withAlpha (a));
            g.drawRect (juce::Rectangle<float> ((float) cx - 3.0f - pad, (float) cy - 3.0f - pad,
                                                6.0f + 2.0f * pad, 6.0f + 2.0f * pad), 1.5f);
        }
    }

    g.setColour (colour);
    g.fillRect (cx - 3, cy - 3, 6, 6);
}

void drawPixelMascot (juce::Graphics& g, int groundCentreX, int groundY, int pxSize, float phaseSec)
{
    // 2.6s hop cycle (crouch -> launch -> apex -> squash -> settle -> rest):
    //   0..10%: crouch (scale 1.12, 0.86)
    //  10..28%: launch up (-14px, scale 0.90, 1.12)
    //  28..42%: apex (-16px, scale 1.0, 1.0)
    //  42..56%: land & squash (0px, scale 1.14, 0.84)
    //  56..66%: rebound settle (0px, scale 0.96, 1.04)
    //  66..78%: return to rest (1.0, 1.0)
    //  78..100%: idle rest
    const float u = std::fmod (std::max (0.0f, phaseSec), 2.6f) / 2.6f;

    float dy = 0.0f;
    float sx = 1.0f;
    float sy = 1.0f;
    float shadowScale = 1.0f;
    float shadowAlpha = 0.14f;

    if (u < 0.10f)
    {
        const float t = smoothstep (0.0f, 0.10f, u);
        sx = lerp (1.0f, 1.12f, t);
        sy = lerp (1.0f, 0.86f, t);
        shadowScale = lerp (1.0f, 1.12f, t);
    }
    else if (u < 0.28f)
    {
        const float t = smoothstep (0.10f, 0.28f, u);
        dy = lerp (0.0f, -12.0f, t);
        sx = lerp (1.12f, 0.90f, t);
        sy = lerp (0.86f, 1.12f, t);
        shadowScale = lerp (1.12f, 0.65f, t);
        shadowAlpha = lerp (0.14f, 0.07f, t);
    }
    else if (u < 0.42f)
    {
        const float t = smoothstep (0.28f, 0.42f, u);
        dy = lerp (-12.0f, -15.0f, t);
        sx = lerp (0.90f, 1.0f, t);
        sy = lerp (1.12f, 1.0f, t);
        shadowScale = lerp (0.65f, 0.55f, t);
        shadowAlpha = lerp (0.07f, 0.05f, t);
    }
    else if (u < 0.56f)
    {
        const float t = smoothstep (0.42f, 0.56f, u);
        dy = lerp (-15.0f, 0.0f, t);
        sx = lerp (1.0f, 1.14f, t);
        sy = lerp (1.0f, 0.84f, t);
        shadowScale = lerp (0.55f, 1.18f, t);
        shadowAlpha = lerp (0.05f, 0.16f, t);
    }
    else if (u < 0.66f)
    {
        const float t = smoothstep (0.56f, 0.66f, u);
        sx = lerp (1.14f, 0.96f, t);
        sy = lerp (0.84f, 1.04f, t);
        shadowScale = lerp (1.18f, 0.98f, t);
    }
    else if (u < 0.78f)
    {
        const float t = smoothstep (0.66f, 0.78f, u);
        sx = lerp (0.96f, 1.0f, t);
        sy = lerp (1.04f, 1.0f, t);
        shadowScale = lerp (0.98f, 1.0f, t);
    }

    // 4.2s blink cycle (92%..96.5% eyes squint)
    const float blinkU = std::fmod (std::max (0.0f, phaseSec), 4.2f) / 4.2f;
    const bool blinking = (blinkU >= 0.92f && blinkU <= 0.965f);

    const float spriteW = 14.0f * (float) pxSize;
    const float spriteH = 10.0f * (float) pxSize;

    // Ground shadow strip directly under the slime
    const float shW = spriteW * 0.72f * shadowScale;
    g.setColour (palette::white.withAlpha (shadowAlpha));
    g.fillRect (juce::Rectangle<float> ((float) groundCentreX - shW * 0.5f, (float) groundY - 3.0f, shW, 3.0f));

    // Transform anchored at bottom-centre of the slime (transform-origin: 50% 100%)
    juce::Graphics::ScopedSaveState save (g);
    const float anchorX = (float) groundCentreX;
    const float anchorY = (float) groundY - 4.0f + dy;
    g.addTransform (juce::AffineTransform::translation (-spriteW * 0.5f, -spriteH)
                        .scaled (sx, sy)
                        .translated (anchorX, anchorY));

    // Subtle red glow under the mascot
    g.setColour (palette::redBright.withAlpha (0.14f));
    g.fillEllipse (-4.0f, -2.0f, spriteW + 8.0f, spriteH + 6.0f);

    for (int row = 0; row < 10; ++row)
    {
        for (int col = 0; col < 14; ++col)
        {
            const char ch = kBlobSprite[row][col];
            if (ch == '.')
                continue;

            juce::Colour c = palette::red;
            if (ch == 'h')
                c = palette::redShine;
            else if (ch == 'm')
                c = palette::bevelRed;
            else if (ch == 'o')
            {
                // During blink, top row of eyes (row 4) closes to body colour
                if (blinking && row == 4)
                    c = palette::red;
                else
                    c = palette::white;
            }

            g.setColour (c);
            g.fillRect (col * pxSize, row * pxSize, pxSize, pxSize);
        }
    }
}

} // namespace pixel
