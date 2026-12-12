#pragma once

#include "PixelLookAndFeel.h"
#include "PluginProcessor.h"

/**
    Terminal-styled drag card: obsidian surface with hard crimson offset
    shadow (3px 3px #1d0c10) that lifts on hover and squashes flat on press.
    Drag out of the plugin directly onto FL Studio's playlist.
*/
class DragTile final : public juce::Component
{
public:
    DragTile (juce::String indexTag, juce::String formatName, juce::String subtitle);

    std::function<juce::File()> fileProvider;

    bool tickAnimation (float dtSeconds);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::File currentFile() const { return fileProvider ? fileProvider() : juce::File(); }

    juce::String tag, format, subtitle;
    bool hover = false;
    bool pressed = false;
    bool dragging = false;
    float hoverAmt = 0.0f;
};

class KlopBeatPullerEditor final : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit KlopBeatPullerEditor (KlopBeatPullerProcessor&);
    ~KlopBeatPullerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refresh();
    void refreshToolStatus();
    void pullOrCancel();
    void rebuildBackground();
    void chooseFolder (const juce::String& title, juce::File start, std::function<void (const juce::File&)> onChosen);

    void paintHeader (juce::Graphics&);
    void paintStatusLine (juce::Graphics&);
    void paintReadoutPanel (juce::Graphics&);
    void paintHeroKey (juce::Graphics&, juce::Rectangle<int> area);

    KlopBeatPullerProcessor& processor;
    PixelLookAndFeel lnf;

    PixelTextField urlBox;
    TerminalButton pasteButton  { "Paste",        TerminalButton::Style::secondary };
    TerminalButton pullButton   { "Pull",         TerminalButton::Style::primary };

    double progress = 0.0;
    juce::ProgressBar progressBar { progress };

    TerminalButton halfButton   { "1/2x",         TerminalButton::Style::secondary, true };
    TerminalButton doubleButton { "2x",           TerminalButton::Style::secondary, true };
    TerminalButton copyButton   { "Copy",         TerminalButton::Style::secondary, true };
    TerminalButton relKeyButton { "Rel Key",      TerminalButton::Style::secondary, true };
    TerminalButton sendAtButton { "Auto-Tune",    TerminalButton::Style::primary,   false };

    DragTile wavTile;
    DragTile mp3Tile;

    TerminalButton playButton   { "Play",         TerminalButton::Style::secondary };
    TerminalButton folderButton { "Folder",       TerminalButton::Style::secondary };
    TerminalButton outputButton { "Output",       TerminalButton::Style::secondary };
    TerminalButton toolsButton  { "Tools",        TerminalButton::Style::secondary };
    juce::ToggleButton trimToggle { "Auto-trim" };

    juce::Image background;
    juce::Rectangle<int> headerArea, toolsBadgeArea, statusArea, panelArea, panelBarArea, panelBodyArea,
                         bpmCellArea, keyCellArea, panelFooterArea, mascotArea;

    // Cached UI state for painting
    bool hasBeat = false;
    bool busy = false;
    bool toolsOk = true;
    juce::String toolsStatusText { "TOOLS OK" };
    juce::String statusMessage { "ready // paste a youtube link to pull" };
    juce::Colour statusColour;
    bool statusIsError = false;
    bool statusIsSuccess = false;

    juce::String beatTitleText;
    juce::String bpmText { "---" };
    juce::String keyRootText { "---" };
    juce::String keyModeText;
    juce::String hintText;
    juce::Colour hintColour;
    juce::String trimText;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::String localError;
    int tick = 0;
    float animSeconds = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KlopBeatPullerEditor)
};
