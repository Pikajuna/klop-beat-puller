#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
    Dark crimson terminal visual design tokens and drawing primitives:
    pure-black surfaces, 1px hairline borders, crimson phosphor accents,
    crisp monospace/sans typography, pixel accents, and the 14x10 slime mascot.
*/
namespace pixel
{

namespace palette
{
// Core dark surfaces
inline const juce::Colour bg              { 0xff000000 };
inline const juce::Colour sunken          { 0xff050505 };
inline const juce::Colour surface         { 0xff0a0a0a };
inline const juce::Colour surface2        { 0xff121212 };
inline const juce::Colour surface3        { 0xff1a1a1a };

// Hairline borders
inline const juce::Colour lineSoft        { 0xff1b1b1b };
inline const juce::Colour line            { 0xff242424 };
inline const juce::Colour lineStrong      { 0xff333333 };

// Text ink hierarchy
inline const juce::Colour ink             { 0xffededed };
inline const juce::Colour ink2            { 0xffa1a1a1 };
inline const juce::Colour ink3            { 0xff7d7d7d };
inline const juce::Colour dimCaption      { 0xff5c5c5c };
inline const juce::Colour white           { 0xffffffff };

// Crimson phosphor accents
inline const juce::Colour red             { 0xffbd1529 };
inline const juce::Colour redBright       { 0xffe1263d };
inline const juce::Colour bevelRed        { 0xff5c0a15 };
inline const juce::Colour redShine        { 0xfff07886 };

// Terminal button & card crimson tints
inline const juce::Colour termFg          { 0xffffb3bd };
inline const juce::Colour termFocusText   { 0xffffe1e5 };
inline const juce::Colour termBorder      { 0xff6b2530 };
inline const juce::Colour termBorderFocus { 0xff6b3a43 };
inline const juce::Colour termBg          { 0xff140708 };
inline const juce::Colour termFocusBg     { 0xff0b0506 };
inline const juce::Colour termShadow      { 0xff2a0b10 };

// Danger button variant (Stop / Cancel)
inline const juce::Colour dangerBtnFg     { 0xffff8a98 };
inline const juce::Colour dangerBtnBorder { 0xff8a1f2e };
inline const juce::Colour dangerBtnBg     { 0xff1a080b };
inline const juce::Colour dangerBtnFill   { 0xffb3122a };
inline const juce::Colour dangerBtnPrompt { 0xffff5c70 };

// Hard offset card shadows
inline const juce::Colour cardShadow      { 0xff1d0c10 };
inline const juce::Colour cardShadowHover { 0xff3a1820 };
inline const juce::Colour cardBorderHover { 0xff6b3a43 };

// Semantic status accents (badges & live indicators)
inline const juce::Colour green           { 0xff6fcda5 };
inline const juce::Colour greenBg         { 0xff0e1d18 };
inline const juce::Colour greenBorder     { 0xff245040 };

inline const juce::Colour amber           { 0xffddb96a };
inline const juce::Colour amberBg         { 0xff1c170e };
inline const juce::Colour amberBorder     { 0xff5a4a26 };

inline const juce::Colour dangerText      { 0xffef909b };
inline const juce::Colour dangerBg        { 0xff241216 };
inline const juce::Colour dangerBorder    { 0xff642029 };
} // namespace palette

// ---- Typography -------------------------------------------------------------
/** Monospace UI font (Cascadia Mono -> Consolas -> default mono). */
juce::Font monoFont (float heightPx, bool bold = false);

/** Clean sans-serif UI font (Segoe UI -> default sans). */
juce::Font sansFont (float heightPx, bool bold = false);

// ---- Visual Primitives ------------------------------------------------------
/** Twinkling pixel cross accent next to the header title. */
void drawPixelCross (juce::Graphics& g, int centreX, int centreY, int pxSize, juce::Colour colour, float alpha = 1.0f);

/** 3 square terminal chrome dots (first dot red + glow when active). */
void drawTerminalDots (juce::Graphics& g, int x, int centreY, bool active);

/** Crisp pixel chevron '>' prompt used inside inputs and stat labels. */
void drawPixelChevron (juce::Graphics& g, int x, int centreY, int scale, juce::Colour colour);

/** Rounded hairline panel with subtle top inner specular highlight. */
void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius,
                juce::Colour fill, juce::Colour border, bool topHighlight = true);

/** Faint horizontal CRT scanlines inside focused terminal surfaces. */
void drawScanlines (juce::Graphics& g, juce::Rectangle<int> bounds, float alpha = 0.028f);

/** Small rounded terminal badge pill (e.g. MIN / MAJ / <kbd>Enter</kbd>). */
void drawTerminalBadge (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text,
                        juce::Colour fill, juce::Colour border, juce::Colour textColour,
                        float fontHeight = 10.5f);

/** Pulsing green (or static crimson) 6x6 pixel status indicator dot. */
void drawStatusSquare (juce::Graphics& g, int centreX, int centreY, juce::Colour colour,
                       bool pulsing, float pulsePhase01);

/**
    Draws the 14x10 pixel slime mascot with squash/stretch hop and eye blink.
    `phaseSec` drives the 2.6s hop cycle and 4.2s blink cycle.
*/
void drawPixelMascot (juce::Graphics& g, int groundCentreX, int groundY, int pxSize, float phaseSec);

} // namespace pixel
