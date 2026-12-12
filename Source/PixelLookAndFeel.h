#pragma once

#include "PixelArt.h"

/**
    Terminal-style button: monospace command with a '$' (or '!') prompt,
    animated left-to-right fill sweep on hover, blinking block cursor,
    press squash onto its hard shadow, and marching pixel stripes while busy.
*/
class TerminalButton final : public juce::TextButton
{
public:
    enum class Style { secondary, primary, danger };

    explicit TerminalButton (const juce::String& name = {}, Style s = Style::secondary, bool isSmall = false);

    void setStyle (Style s);
    Style getStyle() const noexcept { return style; }

    void setSmall (bool isSmall);
    bool isSmall() const noexcept { return small; }

    void setBusy (bool isBusy);
    bool isBusy() const noexcept { return busy; }

    /** Advance hover sweep / busy stripe animations (called from editor timer). Returns true if repaint needed. */
    bool tickAnimation (float dtSeconds, int globalTick);

    float getHoverSweep() const noexcept { return hoverSweep; }
    float getBusyPhase() const noexcept  { return busyPhase; }
    bool isCaretVisible() const noexcept { return caretOn; }

private:
    Style style = Style::secondary;
    bool small = false;
    bool busy = false;
    float hoverSweep = 0.0f;
    float busyPhase = 0.0f;
    bool caretOn = true;
};

/**
    LookAndFeel that renders JUCE controls in the dark crimson terminal style.
*/
class PixelLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PixelLookAndFeel();

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
    void drawProgressBar (juce::Graphics&, juce::ProgressBar&, int width, int height,
                          double progress, const juce::String& textToShow) override;
};

/**
    Mini-terminal input field: 3-dot title bar, crimson '>' pixel prompt,
    monospace text with phosphor focus glow, faint scanlines, and a blinking
    crimson block caret.
*/
class PixelTextField final : public juce::Component,
                             private juce::Timer
{
public:
    PixelTextField();

    juce::String getText() const { return text; }
    void setText (const juce::String&);

    juce::String placeholder;
    juce::String headerTitle { "~/pull-url" };
    std::function<void()> onReturn;

    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override;

private:
    void timerCallback() override;
    void insert (const juce::String&);

    juce::String text;
    bool allSelected = false;
    bool hovered = false;
    bool caretOn = true;
};
