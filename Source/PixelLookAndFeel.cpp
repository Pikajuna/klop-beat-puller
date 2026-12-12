#include "PixelLookAndFeel.h"

#include <cmath>

using namespace pixel;

namespace
{
struct TermColors
{
    juce::Colour fg;
    juce::Colour hoverFg;
    juce::Colour border;
    juce::Colour hoverBorder;
    juce::Colour bg;
    juce::Colour fill;
    juce::Colour prompt;
    juce::Colour hoverPrompt;
    juce::Colour shadow;
    juce::Colour glow;
};

TermColors colorsForStyle (TerminalButton::Style style)
{
    switch (style)
    {
        case TerminalButton::Style::primary:
            return { palette::termFg, palette::white, palette::termBorder, palette::redBright,
                     palette::termBg, palette::redBright, palette::redBright, palette::white,
                     palette::termShadow, palette::redBright.withAlpha (0.50f) };

        case TerminalButton::Style::danger:
            return { palette::dangerBtnFg, palette::white, palette::dangerBtnBorder, palette::dangerBtnFill,
                     palette::dangerBtnBg, palette::dangerBtnFill, palette::dangerBtnPrompt, palette::white,
                     palette::termShadow, palette::redBright.withAlpha (0.45f) };

        case TerminalButton::Style::secondary:
        default:
            return { palette::ink2, palette::ink, palette::lineStrong, juce::Colour (0xff4a4a4a),
                     palette::surface, palette::surface3, palette::ink3, palette::redBright,
                     palette::bg, juce::Colours::transparentBlack };
    }
}

float easeOutCubic (float t)
{
    const float inv = 1.0f - juce::jlimit (0.0f, 1.0f, t);
    return 1.0f - inv * inv * inv;
}
} // namespace

// =============================================================================
TerminalButton::TerminalButton (const juce::String& name, Style s, bool isSmall)
    : juce::TextButton (name), style (s), small (isSmall)
{
}

void TerminalButton::setStyle (Style s)
{
    if (style != s)
    {
        style = s;
        repaint();
    }
}

void TerminalButton::setSmall (bool isSmall)
{
    if (small != isSmall)
    {
        small = isSmall;
        repaint();
    }
}

void TerminalButton::setBusy (bool isBusy)
{
    if (busy != isBusy)
    {
        busy = isBusy;
        repaint();
    }
}

bool TerminalButton::tickAnimation (float dtSeconds, int globalTick)
{
    bool dirty = false;

    const bool hovered = isEnabled() && isMouseOver() && ! busy;
    const float target = hovered ? 1.0f : 0.0f;
    const float rate = hovered ? 6.2f : 7.5f; // ~160ms sweep in, snappy out
    if (std::abs (hoverSweep - target) > 0.002f)
    {
        if (hoverSweep < target)
            hoverSweep = std::min (target, hoverSweep + dtSeconds * rate);
        else
            hoverSweep = std::max (target, hoverSweep - dtSeconds * rate);
        dirty = true;
    }
    else if (hoverSweep != target)
    {
        hoverSweep = target;
        dirty = true;
    }

    if (busy)
    {
        busyPhase = std::fmod (busyPhase + dtSeconds * 2.1f, 1.0f);
        dirty = true;
    }

    const bool nextCaret = ((globalTick / 15) % 2) == 0;
    if (hovered && nextCaret != caretOn)
    {
        caretOn = nextCaret;
        dirty = true;
    }
    else if (! hovered && ! caretOn)
    {
        caretOn = true;
    }

    if (dirty)
        repaint();
    return dirty;
}

// =============================================================================
PixelLookAndFeel::PixelLookAndFeel()
{
    setColourScheme ({ palette::bg, palette::surface, palette::surface, palette::line, palette::ink,
                       palette::redBright, palette::bg, palette::redBright, palette::white });

    setColour (juce::TextButton::buttonColourId, palette::surface);
    setColour (juce::TextButton::textColourOffId, palette::ink2);
    setColour (juce::Label::textColourId, palette::ink);
}

// =============================================================================
void PixelLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                             bool highlighted, bool down)
{
    const auto* btn = dynamic_cast<const TerminalButton*> (&b);
    const auto style = btn != nullptr ? btn->getStyle() : TerminalButton::Style::secondary;
    const bool isSmall = btn != nullptr && btn->isSmall();
    const bool isBusy = btn != nullptr && btn->isBusy();
    const float sweep = btn != nullptr ? easeOutCubic (btn->getHoverSweep()) : (highlighted ? 1.0f : 0.0f);
    const float busyPhase = btn != nullptr ? btn->getBusyPhase() : 0.0f;

    const bool enabled = b.isEnabled();
    const auto tc = colorsForStyle (style);

    const float radius = 6.0f;
    const float shadowH = isSmall ? 1.0f : 2.0f;
    auto bounds = b.getLocalBounds().toFloat().reduced (1.0f, 1.0f);

    // Reserve room for lift (-1px on hover) and bottom hard shadow (2px)
    const float liftY = (enabled && ! down) ? -1.0f * sweep : (enabled && down ? 1.0f : 0.0f);
    auto r = bounds.withTrimmedTop (1.0f).withTrimmedBottom (shadowH + 1.0f).translated (0.0f, liftY);

    if (! enabled)
        g.setOpacity (0.40f);

    // Soft crimson glow behind primary/danger buttons on hover
    if (enabled && sweep > 0.01f && ! down && tc.glow.getAlpha() > 0)
    {
        g.setColour (tc.glow.withMultipliedAlpha (sweep * 0.35f));
        g.fillRoundedRectangle (r.expanded (2.0f, 2.0f), radius + 2.0f);
    }

    // Hard 2px drop shadow below button (collapses on press)
    if (! down)
    {
        const float drop = shadowH + (sweep > 0.5f ? 1.0f : 0.0f);
        g.setColour (tc.shadow);
        g.fillRoundedRectangle (r.translated (0.0f, drop), radius);
    }

    // Base dark surface
    g.setColour (tc.bg);
    g.fillRoundedRectangle (r, radius);

    // Clip animated fill sweep / busy marching stripes inside the rounded rect
    {
        juce::Graphics::ScopedSaveState clipSave (g);
        juce::Path clipPath;
        clipPath.addRoundedRectangle (r, radius);
        g.reduceClipRegion (clipPath);

        if (isBusy)
        {
            // Marching -45 deg diagonal pixel stripes while busy
            g.setColour (palette::white.withAlpha (0.14f));
            const float stripeStep = 12.0f;
            const float offset = std::floor (busyPhase * 4.0f) * (stripeStep * 0.25f);
            for (float x = -r.getHeight() - stripeStep; x < r.getWidth() + r.getHeight() + stripeStep; x += stripeStep)
            {
                juce::Path p;
                const float x0 = r.getX() + x + offset;
                p.startNewSubPath (x0, r.getBottom());
                p.lineTo (x0 + 5.0f, r.getBottom());
                p.lineTo (x0 + 5.0f + r.getHeight(), r.getY());
                p.lineTo (x0 + r.getHeight(), r.getY());
                p.closeSubPath();
                g.fillPath (p);
            }
        }
        else if (enabled && sweep > 0.005f)
        {
            g.setColour (tc.fill);
            g.fillRect (r.getX(), r.getY(), r.getWidth() * sweep, r.getHeight());
        }

        // Subtle 1px top inset specular sheen
        g.setColour (palette::white.withAlpha (0.045f));
        g.fillRect (r.getX() + 2.0f, r.getY() + 1.0f, r.getWidth() - 4.0f, 1.0f);
    }

    // 1px hairline border
    const auto borderCol = enabled ? tc.border.interpolatedWith (tc.hoverBorder, sweep) : tc.border;
    g.setColour (borderCol);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

void PixelLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool highlighted, bool down)
{
    const auto* btn = dynamic_cast<const TerminalButton*> (&b);
    const auto style = btn != nullptr ? btn->getStyle() : TerminalButton::Style::secondary;
    const bool isSmall = btn != nullptr && btn->isSmall();
    const bool isBusy = btn != nullptr && btn->isBusy();
    const float sweep = btn != nullptr ? easeOutCubic (btn->getHoverSweep()) : (highlighted ? 1.0f : 0.0f);
    const bool caretOn = btn != nullptr ? btn->isCaretVisible() : true;

    const bool enabled = b.isEnabled();
    const auto tc = colorsForStyle (style);

    const float shadowH = isSmall ? 1.0f : 2.0f;
    auto bounds = b.getLocalBounds().toFloat().reduced (1.0f, 1.0f);
    const float liftY = (enabled && ! down) ? -1.0f * sweep : (enabled && down ? 1.0f : 0.0f);
    auto r = bounds.withTrimmedTop (1.0f).withTrimmedBottom (shadowH + 1.0f).translated (0.0f, liftY);

    if (! enabled)
        g.setOpacity (0.40f);

    const float fontSize = isSmall ? 11.5f : 12.5f;
    const auto font = monoFont (fontSize, true);
    g.setFont (font);

    const auto label = b.getButtonText();
    const auto fgCol = enabled ? tc.fg.interpolatedWith (tc.hoverFg, sweep) : tc.fg;
    const auto promptCol = enabled ? tc.prompt.interpolatedWith (tc.hoverPrompt, sweep) : tc.prompt;

    if (isSmall)
    {
        g.setColour (fgCol);
        g.drawText (label, r.toNearestInt(), juce::Justification::centred, true);
        return;
    }

    // Full terminal button: "$ " (or "! " for danger) + label + blinking block cursor on hover
    const juce::String promptStr = (style == TerminalButton::Style::danger) ? "!" : "$";
    const float promptW = juce::GlyphArrangement::getStringWidth (font, promptStr);
    const float gap = 6.0f;
    const float labelW = juce::GlyphArrangement::getStringWidth (font, label);
    const float caretW = 6.0f;
    const float caretGap = 5.0f;

    const float totalW = promptW + gap + labelW + caretGap + caretW;
    const float availW = r.getWidth() - 12.0f;
    const bool showCaretSlot = (totalW <= availW);

    const float contentW = showCaretSlot ? totalW : (promptW + gap + std::min (labelW, availW - promptW - gap));
    float x = r.getCentreX() - contentW * 0.5f;
    const int y = r.toNearestInt().getY();
    const int h = r.toNearestInt().getHeight();

    // Prompt glyph
    g.setColour (promptCol);
    g.drawText (promptStr, juce::roundToInt (x), y, juce::roundToInt (promptW + 2.0f), h,
                juce::Justification::centredLeft, false);
    x += promptW + gap;

    // Label
    const float drawLabelW = showCaretSlot ? labelW : std::max (10.0f, availW - promptW - gap);
    g.setColour (fgCol);
    g.drawText (label, juce::roundToInt (x), y, juce::roundToInt (drawLabelW + 2.0f), h,
                juce::Justification::centredLeft, true);
    x += drawLabelW + caretGap;

    // Blinking terminal block cursor when hovered & not busy
    if (showCaretSlot && enabled && ! isBusy && sweep > 0.35f && caretOn)
    {
        const float ch = 12.0f;
        g.setColour (fgCol.withAlpha (0.9f * sweep));
        g.fillRect (x, r.getCentreY() - ch * 0.5f, caretW, ch);
    }
}

void PixelLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();

    const float boxSize = 18.0f;
    auto box = juce::Rectangle<float> (r.getX() + 2.0f, r.getCentreY() - boxSize * 0.5f, boxSize, boxSize);

    // Subtle red glow when checked & hovered
    if (on && highlighted)
    {
        g.setColour (palette::redBright.withAlpha (0.18f));
        g.fillRoundedRectangle (box.expanded (2.0f), 6.0f);
    }

    g.setColour (on ? palette::termBg : palette::sunken);
    g.fillRoundedRectangle (box, 4.0f);

    const auto borderCol = on ? palette::redBright : (highlighted ? palette::termBorderFocus : palette::lineStrong);
    g.setColour (borderCol);
    g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);

    if (on)
    {
        // Crisp 2px-stepped pixel checkmark
        g.setColour (palette::redBright);
        const int bx = juce::roundToInt (box.getX()) + 4;
        const int by = juce::roundToInt (box.getY()) + 4;
        constexpr int pts[][2] = { { 0, 5 }, { 1, 6 }, { 2, 7 }, { 3, 6 }, { 4, 5 }, { 5, 4 }, { 6, 3 }, { 7, 2 }, { 8, 1 } };
        for (const auto& p : pts)
            g.fillRect (bx + p[0], by + p[1], 2, 2);
    }

    auto textArea = r.withTrimmedLeft (box.getRight() + 8.0f).toNearestInt();
    g.setFont (monoFont (12.0f, on));
    g.setColour (on ? palette::ink : (highlighted ? palette::ink : palette::ink2));
    g.drawText (b.getButtonText(), textArea, juce::Justification::centredLeft, true);
}

void PixelLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    const auto& props = label.getProperties();
    const float fontSize = (float) props.getWithDefault ("fontSize", 12.0);
    const bool bold = (bool) props.getWithDefault ("bold", false);
    const bool useSans = (bool) props.getWithDefault ("sans", false);

    g.setFont (useSans ? sansFont (fontSize, bold) : monoFont (fontSize, bold));
    g.setColour (label.findColour (juce::Label::textColourId));
    g.drawText (label.getText(), label.getLocalBounds(), label.getJustificationType(), true);
}

void PixelLookAndFeel::drawProgressBar (juce::Graphics& g, juce::ProgressBar&, int width, int height,
                                        double progress, const juce::String&)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    drawPanel (g, r, 4.0f, palette::sunken, palette::line, false);

    auto inner = r.reduced (2.0f);
    constexpr int segW = 6;
    constexpr int gap = 2;
    const int step = segW + gap;
    const int totalSegs = std::max (1, (int) inner.getWidth() / step);

    juce::Graphics::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (inner, 2.0f);
    g.reduceClipRegion (clip);

    if (progress < 0.0)
    {
        // Indeterminate: glowing 6-segment crimson pulse bouncing across
        const auto t = juce::Time::getMillisecondCounter() / 55;
        const int span = std::max (1, totalSegs - 6);
        const int pos = (int) (t % (unsigned) (2 * span));
        const int start = pos < span ? pos : 2 * span - pos;

        const float glowX = inner.getX() + (float) (start * step);
        g.setColour (palette::redBright.withAlpha (0.28f));
        g.fillRect (glowX - 4.0f, inner.getY(), (float) (6 * step + 8), inner.getHeight());

        for (int i = start; i < std::min (totalSegs, start + 6); ++i)
        {
            g.setColour (palette::redBright);
            g.fillRect ((int) inner.getX() + i * step, (int) inner.getY(), segW, (int) inner.getHeight());
        }
        return;
    }

    const int lit = (int) std::floor (juce::jlimit (0.0, 1.0, progress) * totalSegs + 0.0001);
    if (lit <= 0)
        return;

    // Soft phosphor trail behind active segments
    g.setColour (palette::redBright.withAlpha (0.18f));
    g.fillRect (inner.getX(), inner.getY(), (float) (lit * step), inner.getHeight());

    for (int i = 0; i < lit; ++i)
    {
        const bool isHead = (i == lit - 1 && progress < 0.999);
        g.setColour (isHead ? palette::termFg : palette::redBright);
        g.fillRect ((int) inner.getX() + i * step, (int) inner.getY(), segW, (int) inner.getHeight());
    }
}

// =============================================================================
PixelTextField::PixelTextField()
{
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::IBeamCursor);
}

void PixelTextField::setText (const juce::String& t)
{
    text = t.removeCharacters ("\r\n\t");
    allSelected = false;
    repaint();
}

void PixelTextField::insert (const juce::String& s)
{
    const auto clean = s.removeCharacters ("\r\n\t");
    text = allSelected ? clean : text + clean;
    allSelected = false;
    repaint();
}

void PixelTextField::paint (juce::Graphics& g)
{
    const bool focused = hasKeyboardFocus (false);
    auto outer = getLocalBounds().toFloat().reduced (2.0f);
    const float radius = 8.0f;

    // Outer crimson focus halo
    if (focused)
    {
        g.setColour (palette::redBright.withAlpha (0.14f));
        g.fillRoundedRectangle (outer.expanded (2.0f), radius + 2.0f);
    }

    // Clip interior to rounded box
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (outer, radius);
        g.reduceClipRegion (clip);

        // Mini-terminal top bar (22px tall)
        const float barH = 22.0f;
        auto bar = outer.withHeight (barH);
        auto body = outer.withTrimmedTop (barH);

        g.setColour (palette::surface);
        g.fillRect (bar);

        // Body background
        g.setColour (focused ? palette::termFocusBg : palette::sunken);
        g.fillRect (body);

        // Subtle horizontal scanlines when focused
        if (focused)
            drawScanlines (g, body.toNearestInt(), 0.028f);

        // Divider line under bar
        g.setColour (palette::lineSoft);
        g.fillRect (bar.getX(), bar.getBottom() - 1.0f, bar.getWidth(), 1.0f);

        // Top bar contents: 3 terminal dots + "~/pull-url" + "<kbd>Enter</kbd>" pill
        drawTerminalDots (g, (int) bar.getX() + 10, (int) bar.getCentreY(), focused);

        g.setFont (monoFont (10.5f, true));
        g.setColour (focused ? palette::ink2 : palette::ink3);
        g.drawText (headerTitle, (int) bar.getX() + 44, (int) bar.getY(),
                    (int) bar.getWidth() - 106, (int) bar.getHeight(),
                    juce::Justification::centredLeft, false);

        drawTerminalBadge (g, { bar.getRight() - 54.0f, bar.getCentreY() - 7.5f, 44.0f, 15.0f },
                           "ENTER", palette::surface2, palette::lineStrong, palette::ink3, 9.5f);

        // Body contents: pixel '>' chevron + URL text + blinking crimson caret
        const int promptX = (int) body.getX() + 12;
        drawPixelChevron (g, promptX, (int) body.getCentreY(), 2,
                          focused ? palette::redBright : palette::termBorder);

        auto textArea = body.toNearestInt().withTrimmedLeft (28).withTrimmedRight (12);
        const auto font = monoFont (13.0f, false);
        g.setFont (font);

        if (text.isEmpty() && ! focused)
        {
            g.setColour (juce::Colour (0xff565656));
            g.drawText (placeholder, textArea, juce::Justification::centredLeft, true);
        }
        else
        {
            // Keep tail visible for long URLs so the caret never clips off-screen
            auto visible = text;
            const int maxTextW = std::max (20, textArea.getWidth() - 14);
            while (visible.isNotEmpty() && juce::GlyphArrangement::getStringWidth (font, visible) > (float) maxTextW)
                visible = visible.substring (1);

            const int tw = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, visible));
            const int cy = textArea.getCentreY();

            if (allSelected && text.isNotEmpty())
            {
                g.setColour (palette::redBright);
                g.fillRoundedRectangle ((float) textArea.getX() - 2.0f, (float) cy - 9.0f, (float) tw + 4.0f, 18.0f, 3.0f);
                g.setColour (palette::white);
                g.drawText (visible, textArea, juce::Justification::centredLeft, false);
            }
            else if (visible.isNotEmpty())
            {
                if (focused)
                {
                    // Subtle crimson phosphor glow behind focused input text
                    g.setColour (palette::redBright.withAlpha (0.35f));
                    g.drawText (visible, textArea.translated (0, 0), juce::Justification::centredLeft, false);
                }
                g.setColour (focused ? palette::termFocusText : palette::ink);
                g.drawText (visible, textArea, juce::Justification::centredLeft, false);
            }
            else if (focused)
            {
                g.setColour (juce::Colour (0xff444444));
                g.drawText (placeholder, textArea.withTrimmedLeft (10), juce::Justification::centredLeft, true);
            }

            if (focused && caretOn)
            {
                const int caretX = textArea.getX() + tw + (tw > 0 ? 2 : 0);
                g.setColour (palette::redBright.withAlpha (0.35f));
                g.fillRect (caretX - 1, cy - 8, 9, 16);
                g.setColour (palette::redBright);
                g.fillRect (caretX, cy - 7, 7, 14);
            }
        }
    }

    // Top inner specular highlight + outer border
    g.setColour (palette::white.withAlpha (0.03f));
    g.fillRect (outer.getX() + radius, outer.getY() + 1.0f, outer.getWidth() - 2.0f * radius, 1.0f);

    const auto borderCol = focused ? palette::termBorderFocus : (hovered ? palette::lineStrong : palette::line);
    g.setColour (borderCol);
    g.drawRoundedRectangle (outer.reduced (0.5f), radius, 1.0f);
}

bool PixelTextField::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    const auto code = key.getKeyCode();

    if (mods.isCommandDown() && (code == 'V' || code == 'v'))
    {
        insert (juce::SystemClipboard::getTextFromClipboard().trim());
        return true;
    }
    if (mods.isCommandDown() && (code == 'A' || code == 'a'))
    {
        allSelected = true;
        repaint();
        return true;
    }
    if (mods.isCommandDown() && (code == 'C' || code == 'c'))
    {
        juce::SystemClipboard::copyTextToClipboard (text);
        return true;
    }
    if (key == juce::KeyPress::backspaceKey)
    {
        text = allSelected ? juce::String() : text.dropLastCharacters (1);
        allSelected = false;
        repaint();
        return true;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::escapeKey)
    {
        if (allSelected || key == juce::KeyPress::escapeKey)
            text.clear();
        allSelected = false;
        repaint();
        return true;
    }
    if (key == juce::KeyPress::returnKey)
    {
        if (onReturn)
            onReturn();
        return true;
    }

    const auto ch = key.getTextCharacter();
    if (ch >= 32 && ! mods.isCommandDown())
    {
        insert (juce::String::charToString (ch));
        return true;
    }
    return false;
}

void PixelTextField::mouseEnter (const juce::MouseEvent&) { hovered = true; repaint(); }
void PixelTextField::mouseExit  (const juce::MouseEvent&) { hovered = false; repaint(); }

void PixelTextField::mouseDown (const juce::MouseEvent&)
{
    allSelected = false;
    grabKeyboardFocus();
    repaint();
}

void PixelTextField::mouseDoubleClick (const juce::MouseEvent&)
{
    allSelected = true;
    repaint();
}

void PixelTextField::focusGained (FocusChangeType)
{
    caretOn = true;
    startTimer (500);
    repaint();
}

void PixelTextField::focusLost (FocusChangeType)
{
    stopTimer();
    allSelected = false;
    repaint();
}

void PixelTextField::timerCallback()
{
    caretOn = ! caretOn;
    repaint();
}
