#include "PixelLookAndFeel.h"

using namespace pixel;

PixelLookAndFeel::PixelLookAndFeel()
{
    setColourScheme ({ palette::night, palette::panel, palette::panel, palette::line, palette::text,
                       palette::white, palette::ink, palette::white, palette::ink });

    setColour (juce::TextButton::buttonColourId, palette::panelHi);
    setColour (juce::TextButton::textColourOffId, palette::text);
    setColour (juce::Label::textColourId, palette::text);
}

// =============================================================================
void PixelLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base,
                                             bool highlighted, bool down)
{
    auto r = snap (b.getLocalBounds(), px);
    const bool enabled = b.isEnabled();
    const bool isLight = enabled && base.getBrightness() > 0.65f;

    juce::Colour fill = enabled ? base : palette::panel;
    if (enabled && highlighted && ! down)
        fill = isLight ? fill.darker (0.10f) : fill.brighter (0.18f);

    if (down)
    {
        // pressed: sink by one pixel, swap the bevel
        g.setColour (palette::ink);
        g.fillRect (r.removeFromTop (px));
        drawBevelBox (g, r, fill.darker (0.15f), fill.darker (0.55f),
                      isLight ? palette::white : fill.brighter (0.3f), palette::ink, px);
        return;
    }

    // drop shadow under the button
    g.setColour (palette::ink);
    g.fillRect (r.removeFromBottom (px).reduced (px, 0));
    const auto lightEdge = isLight ? palette::white : fill.brighter (0.45f);
    const auto darkEdge  = isLight ? palette::mid   : fill.darker (0.55f);
    drawBevelBox (g, r, fill, lightEdge, darkEdge, palette::ink, px);

    if (! enabled)
        fillDither (g, r.reduced (px * 2), palette::panel, palette::ink, 0.30f, px);
}

void PixelLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    auto r = b.getLocalBounds().withTrimmedBottom (px);
    if (down)
        r = r.withTrimmedTop (2 * px);

    const auto bg = b.findColour (juce::TextButton::buttonColourId);
    const bool isLightBg = b.isEnabled() && bg.getBrightness() > 0.65f;
    const auto colour = b.isEnabled() ? b.findColour (juce::TextButton::textColourOffId) : palette::line;
    const int scale = textWidth (b.getButtonText(), 2) <= r.getWidth() - 8 ? 2 : 1;
    const auto shadow = (b.isEnabled() && ! isLightBg)
                            ? std::optional<juce::Colour> (palette::ink.withAlpha (0.65f))
                            : std::nullopt;
    drawTextIn (g, b.getButtonText().toUpperCase(), r, scale, juce::Justification::centred, colour, shadow);
}

void PixelLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds();
    auto box = juce::Rectangle<int> (0, 0, 9 * px, 9 * px).withCentre ({ r.getX() + 6 * px, r.getCentreY() });
    box = snap (box, px);

    drawBevelBox (g, box, palette::ink, palette::ink, palette::panelHi, highlighted ? palette::white : palette::line, px);

    if (b.getToggleState())
    {
        // pixel check mark
        g.setColour (palette::white);
        const int x = box.getX(), y = box.getY();
        const int pts[][2] = { { 2, 4 }, { 3, 5 }, { 4, 6 }, { 5, 5 }, { 6, 4 }, { 7, 3 }, { 7, 2 } };
        for (const auto& p : pts)
            g.fillRect (x + p[0] * px, y + p[1] * px, px, px);
        g.fillRect (x + 2 * px, y + 5 * px, px, px);
        g.fillRect (x + 3 * px, y + 6 * px, px, px);
    }

    auto textArea = r.withTrimmedLeft (box.getRight() + 3 * px);
    drawTextIn (g, b.getButtonText().toUpperCase(), textArea, 2, juce::Justification::centredLeft,
                b.getToggleState() ? palette::text : palette::dim, palette::ink);
}

void PixelLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    const auto& props = label.getProperties();
    const int scale = props.getWithDefault ("pxScale", 2);
    const bool wrap = props.getWithDefault ("wrap", false);
    const bool shadow = props.getWithDefault ("shadow", true);

    const auto colour = label.findColour (juce::Label::textColourId);
    const auto text = label.getText();
    const auto sh = shadow ? std::optional<juce::Colour> (palette::ink) : std::nullopt;

    if (wrap)
        drawWrapped (g, text, label.getLocalBounds(), scale, colour, sh);
    else
        drawTextIn (g, text, label.getLocalBounds(), scale, label.getJustificationType(), colour, sh);
}

void PixelLookAndFeel::drawProgressBar (juce::Graphics& g, juce::ProgressBar&, int width, int height,
                                        double progress, const juce::String&)
{
    auto r = snap ({ 0, 0, width, height }, px);
    drawBevelBox (g, r, palette::ink, palette::ink, palette::panelHi, palette::line, px);

    auto inner = r.reduced (2 * px);
    constexpr int segment = 5 * px;
    constexpr int gap = px;
    const int segments = inner.getWidth() / (segment + gap);

    if (progress < 0.0)
    {
        // indeterminate: a 4-segment block bouncing along
        const auto t = juce::Time::getMillisecondCounter() / 60;
        const int span = std::max (1, segments - 4);
        const int pos = (int) (t % (unsigned) (2 * span));
        const int start = pos < span ? pos : 2 * span - pos;
        for (int i = start; i < start + 4; ++i)
        {
            g.setColour (palette::white);
            g.fillRect (inner.getX() + i * (segment + gap), inner.getY(), segment, inner.getHeight());
        }
        return;
    }

    const int lit = (int) std::floor (juce::jlimit (0.0, 1.0, progress) * segments + 0.0001);
    for (int i = 0; i < lit; ++i)
    {
        const auto seg = juce::Rectangle<int> (inner.getX() + i * (segment + gap), inner.getY(), segment, inner.getHeight());
        const float t = segments > 1 ? (float) i / (float) (segments - 1) : 0.0f;
        fillDither (g, seg, palette::dim, palette::white, t, px);
        g.setColour (palette::white.withAlpha (0.45f));
        g.fillRect (seg.withHeight (px));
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
    constexpr int px = PixelLookAndFeel::px;
    const bool focused = hasKeyboardFocus (false);
    auto r = snap (getLocalBounds(), px);

    drawBevelBox (g, r, palette::ink, palette::ink, palette::panelHi, focused ? palette::white : palette::line, px);

    auto area = r.reduced (6 * px, 0);
    const int scale = 2;
    const int caretW = 6 * scale;

    if (text.isEmpty() && ! focused)
    {
        drawTextIn (g, placeholder, area, scale, juce::Justification::centredLeft, palette::dim);
        return;
    }

    // show the tail of long text so the caret stays visible
    auto visible = text;
    while (visible.isNotEmpty() && textWidth (visible, scale) > area.getWidth() - caretW - 2 * px)
        visible = visible.substring (1);

    const int tw = textWidth (visible, scale);
    const int y = area.getCentreY() - textHeight (scale) / 2;

    if (allSelected && text.isNotEmpty())
    {
        g.setColour (palette::white);
        g.fillRect (area.getX() - px, y - 2 * px, tw + 2 * px, textHeight (scale) + 4 * px);
        drawText (g, visible, area.getX(), y, scale, palette::ink);
    }
    else
    {
        drawText (g, visible, area.getX(), y, scale, palette::text);
    }

    if (focused && caretOn)
    {
        g.setColour (palette::white);
        g.fillRect (area.getX() + tw + (tw > 0 ? 2 * px : 0), y - px, 5 * scale, textHeight (scale) + 2 * px);
    }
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
    startTimer (450);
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
