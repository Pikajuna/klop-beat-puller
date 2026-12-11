#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

/**
    8/16-bit style drawing kit: a hand-made 5x7 bitmap font, ordered (Bayer 4x4)
    dithering, and blocky bevelled boxes. Everything is drawn in whole "pixels"
    of `px` screen pixels so the UI stays crisp and chunky.
*/
namespace pixel
{

namespace palette
{
// 100% achromatic dark monochrome palette (black / charcoal / grey / white)
inline const juce::Colour ink      { 0xff050505 };
inline const juce::Colour night    { 0xff0c0c0c };
inline const juce::Colour dusk     { 0xff1c1c1c };
inline const juce::Colour panel    { 0xff141414 };
inline const juce::Colour panelHi  { 0xff2b2b2b };
inline const juce::Colour line     { 0xff4c4c4c };
inline const juce::Colour mid      { 0xff707070 };
inline const juce::Colour dim      { 0xff989898 };
inline const juce::Colour text     { 0xffe8e8e8 };
inline const juce::Colour white    { 0xffffffff };
inline const juce::Colour tileWav  { 0xff2d2d2d };
inline const juce::Colour tileMp3  { 0xff1f1f1f };
} // namespace palette

// ---- text -------------------------------------------------------------------
/** True when every character has a bitmap glyph (printable ASCII). */
bool canDraw (const juce::String& text);

int textWidth (const juce::String& text, int scale);
inline int textHeight (int scale) { return 7 * scale; }

void drawText (juce::Graphics&, const juce::String& text, int x, int y, int scale,
               juce::Colour colour, std::optional<juce::Colour> shadow = {});

/** Single line inside `area`, truncated with ".." if too wide. */
void drawTextIn (juce::Graphics&, const juce::String& text, juce::Rectangle<int> area, int scale,
                 juce::Justification, juce::Colour colour, std::optional<juce::Colour> shadow = {});

/** Word-wrapped text from the top of `area`. Returns the number of lines drawn. */
int drawWrapped (juce::Graphics&, const juce::String& text, juce::Rectangle<int> area, int scale,
                 juce::Colour colour, std::optional<juce::Colour> shadow = {});

// ---- fills ------------------------------------------------------------------
/** Ordered dither between a (mix 0) and b (mix 1), in 17 levels. */
void fillDither (juce::Graphics&, juce::Rectangle<int> area, juce::Colour a, juce::Colour b, float mix, int px);

/** Vertical dithered gradient, banded per pixel row. */
void fillDitherGradient (juce::Graphics&, juce::Rectangle<int> area, juce::Colour top, juce::Colour bottom, int px);

/** Notched-corner box with a 1-pixel outline and light/dark bevel edges. */
void drawBevelBox (juce::Graphics&, juce::Rectangle<int> area, juce::Colour fill, juce::Colour light,
                   juce::Colour dark, juce::Colour outline, int px);

/** Snap a rectangle to the pixel grid. */
juce::Rectangle<int> snap (juce::Rectangle<int> r, int px);

} // namespace pixel
