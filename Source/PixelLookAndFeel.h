#pragma once

#include "PixelArt.h"

/**
    LookAndFeel that draws JUCE widgets in the pixel style.

    Per-component knobs (Component::getProperties()):
      Label:  "pxScale" (int, default 2), "wrap" (bool), "shadow" (bool, default true)
*/
class PixelLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    static constexpr int px = 2; // one "pixel" = 2 screen pixels

    PixelLookAndFeel();

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
    void drawProgressBar (juce::Graphics&, juce::ProgressBar&, int width, int height,
                          double progress, const juce::String& textToShow) override;
};

/** Single-line pixel-font text field (JUCE's TextEditor can't use a bitmap font). */
class PixelTextField final : public juce::Component,
                             private juce::Timer
{
public:
    PixelTextField();

    juce::String getText() const { return text; }
    void setText (const juce::String&);

    juce::String placeholder;
    std::function<void()> onReturn;

    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override;

private:
    void timerCallback() override;
    void insert (const juce::String&);

    juce::String text;
    bool allSelected = false;
    bool caretOn = true;
};
