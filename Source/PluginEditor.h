#pragma once

#include "PixelLookAndFeel.h"
#include "PluginProcessor.h"

/** A tile you drag out of the plugin onto FL Studio's playlist (or anywhere). */
class DragTile final : public juce::Component
{
public:
    DragTile (juce::String formatName, juce::String subtitle, juce::Colour accent, juce::Colour accentDark);

    std::function<juce::File()> fileProvider;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::File currentFile() const { return fileProvider ? fileProvider() : juce::File(); }

    juce::String format, subtitle;
    juce::Colour accent, accentDark;
    bool hover = false;
    bool pressed = false;
    bool dragging = false;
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

    static void setupLabel (juce::Label&, int scale, juce::Colour, bool wrap = false);

    KlopBeatPullerProcessor& processor;
    PixelLookAndFeel lnf;

    PixelTextField urlBox;
    juce::TextButton pasteButton { "Paste" };
    juce::TextButton pullButton { "Pull" };

    double progress = 0.0;
    juce::ProgressBar progressBar { progress };
    juce::Label statusLabel;

    juce::Label beatTitle;
    juce::TextButton halfButton { "1/2x" };
    juce::TextButton doubleButton { "2x" };
    juce::TextButton copyButton { "Copy" };
    juce::TextButton relKeyButton { "Rel Key" };
    juce::TextButton sendAtButton { "To Auto-Tune" };
    juce::Label tempoHint;
    juce::Label trimInfo;

    DragTile wavTile;
    DragTile mp3Tile;

    juce::TextButton playButton { "Play" };
    juce::TextButton folderButton { "Folder" };
    juce::TextButton outputButton { "Output" };
    juce::TextButton toolsButton { "Tools" };
    juce::ToggleButton trimToggle { "Auto-trim" };
    juce::Label toolsLabel;

    juce::Image background;
    juce::Rectangle<int> headerArea, resultArea, bpmArea, keyArea, dividerArea, spinnerArea;
    juce::String bpmText { "---" };
    juce::String keyRootText { "---" };
    juce::String keyModeText;
    bool busy = false;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::String localError; // validation error from the last Pull click
    int tick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KlopBeatPullerEditor)
};
