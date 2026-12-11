#include "PluginEditor.h"

using namespace pixel;

namespace
{
constexpr int px = PixelLookAndFeel::px;
constexpr int kWidth = 640;
constexpr int kHeight = 488;
} // namespace

// =============================================================================
DragTile::DragTile (juce::String formatName, juce::String sub, juce::Colour a, juce::Colour aDark)
    : format (std::move (formatName)), subtitle (std::move (sub)), accent (a), accentDark (aDark)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragTile::paint (juce::Graphics& g)
{
    const auto file = currentFile();
    const bool ready = file.existsAsFile();
    auto r = snap (getLocalBounds(), px);

    // shadow + sink when pressed
    if (pressed && ready)
        r = r.withTrimmedTop (px);
    else
    {
        g.setColour (palette::ink);
        g.fillRect (r.removeFromBottom (px).reduced (px, 0));
    }

    const auto fill = ready ? (hover ? accentDark.brighter (0.15f) : accentDark) : palette::panel;
    drawBevelBox (g, r, fill, ready ? accent : palette::panelHi, ready ? accentDark.darker (0.6f) : palette::ink,
                  palette::ink, px);

    if (ready)
        fillDither (g, r.reduced (2 * px).removeFromBottom (r.getHeight() / 3), fill, accentDark.darker (0.4f), 0.5f, px);
    else
        fillDither (g, r.reduced (2 * px), palette::panel, palette::night, 0.5f, px);

    auto content = r.reduced (8 * px, 6 * px);

    // grip arrow ">>" on the right
    auto grip = content.removeFromRight (20 * px);
    drawTextIn (g, ">>", grip, 3, juce::Justification::centred, ready ? palette::text : palette::line, palette::ink);

    drawTextIn (g, format, content.removeFromTop (7 * 4), 4, juce::Justification::topLeft,
                ready ? palette::text : palette::dim, palette::ink);
    content.removeFromTop (4 * px);
    drawTextIn (g, ready ? subtitle : juce::String ("NOTHING PULLED YET"), content.removeFromTop (14), 2,
                juce::Justification::topLeft, ready ? palette::yellow : palette::line, palette::ink);
    content.removeFromTop (3 * px);
    if (ready)
        drawTextIn (g, file.getFileNameWithoutExtension(), content.removeFromTop (14), 2,
                    juce::Justification::topLeft, palette::text.withAlpha (0.8f), palette::ink);
}

void DragTile::mouseEnter (const juce::MouseEvent&) { hover = true;  repaint(); }
void DragTile::mouseExit  (const juce::MouseEvent&) { hover = false; repaint(); }
void DragTile::mouseDown  (const juce::MouseEvent&) { pressed = true; repaint(); }
void DragTile::mouseUp    (const juce::MouseEvent&) { pressed = false; dragging = false; repaint(); }

void DragTile::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5)
        return;

    const auto file = currentFile();
    if (! file.existsAsFile())
        return;

    dragging = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                               [safe = juce::Component::SafePointer<DragTile> (this)]
                                                               {
                                                                   if (safe != nullptr)
                                                                   {
                                                                       safe->dragging = false;
                                                                       safe->pressed = false;
                                                                       safe->repaint();
                                                                   }
                                                               });
}

// =============================================================================
void KlopBeatPullerEditor::setupLabel (juce::Label& l, int scale, juce::Colour colour, bool wrap)
{
    l.getProperties().set ("pxScale", scale);
    l.getProperties().set ("wrap", wrap);
    l.setColour (juce::Label::textColourId, colour);
    l.setJustificationType (juce::Justification::centredLeft);
    l.setInterceptsMouseClicks (false, false);
}

KlopBeatPullerEditor::KlopBeatPullerEditor (KlopBeatPullerProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      wavTile ("WAV", "DRAG TO TRACK 1", palette::cyan, palette::cyanLo),
      mp3Tile ("MP3", "DRAG TO TRACK 1", palette::orange, palette::orangeLo)
{
    setLookAndFeel (&lnf);

    urlBox.placeholder = "PASTE A YOUTUBE LINK...";
    urlBox.onReturn = [this] { pullOrCancel(); };
    addAndMakeVisible (urlBox);

    for (auto* b : { &pasteButton, &pullButton, &halfButton, &doubleButton, &copyButton,
                     &playButton, &folderButton, &outputButton, &toolsButton })
    {
        b->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (*b);
    }
    pullButton.setColour (juce::TextButton::buttonColourId, palette::orange);
    pullButton.setColour (juce::TextButton::textColourOffId, palette::text);
    playButton.setColour (juce::TextButton::buttonColourId, palette::cyanLo);

    pasteButton.onClick = [this] { urlBox.setText (juce::SystemClipboard::getTextFromClipboard().trim()); };
    pullButton.onClick = [this] { pullOrCancel(); };

    halfButton.onClick   = [this] { processor.multiplyDisplayBpm (0.5); refresh(); };
    doubleButton.onClick = [this] { processor.multiplyDisplayBpm (2.0); refresh(); };
    copyButton.onClick   = [this]
    {
        const auto bpm = processor.getDisplayBpm();
        if (bpm > 0.0)
        {
            juce::SystemClipboard::copyTextToClipboard (klop::BpmDetector::formatBpm (bpm));
            localError.clear();
            statusLabel.setText ("COPIED " + klop::BpmDetector::formatBpm (bpm) + " - PASTE INTO FL'S TEMPO BOX",
                                 juce::dontSendNotification);
        }
    };

    playButton.onClick = [this] { processor.togglePreview(); refresh(); };
    folderButton.onClick = [this]
    {
        if (auto beat = processor.getCurrentBeat(); beat && beat->mp3File.existsAsFile())
            beat->mp3File.revealToUser();
        else
        {
            processor.getOutputDir().createDirectory();
            processor.getOutputDir().startAsProcess();
        }
    };
    outputButton.onClick = [this]
    {
        chooseFolder ("Where should pulled beats be saved?", processor.getOutputDir(),
                      [this] (const juce::File& dir) { processor.setOutputDir (dir); });
    };
    toolsButton.onClick = [this]
    {
        chooseFolder ("Folder that contains yt-dlp.exe and ffmpeg.exe", processor.getToolsDir(),
                      [this] (const juce::File& dir) { processor.setToolsDir (dir); refreshToolStatus(); });
    };

    trimToggle.setToggleState (processor.getAutoTrim(), juce::dontSendNotification);
    trimToggle.onClick = [this] { processor.setAutoTrim (trimToggle.getToggleState()); };
    trimToggle.setTooltip ("Cut the silence before the first beat so the clip starts on the grid");
    trimToggle.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (trimToggle);

    progressBar.setPercentageDisplay (false);
    addAndMakeVisible (progressBar);

    setupLabel (statusLabel, 2, palette::dim);
    setupLabel (beatTitle, 2, palette::text);
    setupLabel (tempoHint, 2, palette::dim);
    setupLabel (trimInfo, 2, palette::dim);
    setupLabel (toolsLabel, 2, palette::green);
    toolsLabel.setJustificationType (juce::Justification::centredRight);

    for (auto* l : { &statusLabel, &beatTitle, &tempoHint, &trimInfo, &toolsLabel })
        addAndMakeVisible (*l);

    wavTile.fileProvider = [this] { auto b = processor.getCurrentBeat(); return b ? b->wavFile : juce::File(); };
    mp3Tile.fileProvider = [this] { auto b = processor.getCurrentBeat(); return b ? b->mp3File : juce::File(); };
    addAndMakeVisible (wavTile);
    addAndMakeVisible (mp3Tile);

    setSize (kWidth, kHeight);
    refreshToolStatus();
    refresh();
    startTimerHz (15);
}

KlopBeatPullerEditor::~KlopBeatPullerEditor()
{
    setLookAndFeel (nullptr);
}

// =============================================================================
void KlopBeatPullerEditor::rebuildBackground()
{
    background = juce::Image (juce::Image::RGB, getWidth(), getHeight(), true);
    juce::Graphics g (background);

    // sky: chunky 4-px dither from night to dusk
    fillDitherGradient (g, getLocalBounds(), palette::night, palette::dusk, 4);

    // deterministic star field in the header
    juce::Random rng (1337);
    for (int i = 0; i < 46; ++i)
    {
        const int x = rng.nextInt (getWidth() / px) * px;
        const int y = rng.nextInt (headerArea.getBottom() / px) * px;
        g.setColour (rng.nextBool() ? palette::dim : palette::line);
        g.fillRect (x, y, px, px);
    }

    // title
    const int titleScale = 4;
    const int ty = headerArea.getCentreY() - textHeight (titleScale) / 2;
    drawText (g, "KLOP", headerArea.getX(), ty, titleScale, palette::orange, palette::ink);
    drawText (g, "BEAT PULLER", headerArea.getX() + textWidth ("KLOP ", titleScale), ty, titleScale,
              palette::text, palette::ink);

    // underline of alternating pixels
    for (int x = 0; x < getWidth(); x += 2 * px)
    {
        g.setColour (palette::orange);
        g.fillRect (x, headerArea.getBottom() + 2 * px, px, px);
    }

    // result panel
    drawBevelBox (g, resultArea, palette::panel, palette::panelHi, palette::ink, palette::ink, px);
    fillDither (g, resultArea.reduced (2 * px).removeFromBottom (resultArea.getHeight() / 2),
                palette::panel, palette::night, 0.35f, px);

    // CRT scanlines
    g.setColour (palette::ink.withAlpha (0.18f));
    for (int y = 0; y < getHeight(); y += 2 * px)
        g.fillRect (0, y, getWidth(), 1);
}

void KlopBeatPullerEditor::paint (juce::Graphics& g)
{
    if (background.isValid())
        g.drawImageAt (background, 0, 0);
    else
        g.fillAll (palette::night);

    // big BPM digits
    const int scale = 8;
    const int y = bpmArea.getCentreY() - textHeight (scale) / 2;
    const bool hasBpm = bpmText != "---";
    drawText (g, bpmText, bpmArea.getX() + 4, y + 4, scale, palette::ink);
    drawText (g, bpmText, bpmArea.getX(), y, scale, hasBpm ? palette::orange : palette::line);
    drawText (g, "BPM", bpmArea.getX() + textWidth (bpmText, scale) + 4 * px, y + textHeight (scale) - textHeight (3),
              3, hasBpm ? palette::yellow : palette::line, palette::ink);

    // busy spinner: three blocks, one lit, marching
    if (busy)
    {
        const int lit = (tick / 3) % 3;
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (i == lit ? palette::yellow : palette::line);
            g.fillRect (spinnerArea.getX() + i * 4 * px, spinnerArea.getCentreY() - 2 * px, 3 * px, 3 * px);
        }
    }
}

void KlopBeatPullerEditor::resized()
{
    auto area = getLocalBounds().reduced (14);

    headerArea = area.removeFromTop (40);
    toolsLabel.setBounds (headerArea.withTrimmedLeft (headerArea.getWidth() - 200));
    area.removeFromTop (14);

    auto urlRow = area.removeFromTop (40);
    pullButton.setBounds (urlRow.removeFromRight (96));
    urlRow.removeFromRight (8);
    pasteButton.setBounds (urlRow.removeFromRight (96));
    urlRow.removeFromRight (8);
    urlBox.setBounds (urlRow);

    area.removeFromTop (10);
    progressBar.setBounds (area.removeFromTop (16));
    area.removeFromTop (6);
    auto statusRow = area.removeFromTop (16);
    spinnerArea = statusRow.removeFromLeft (12 * px);
    statusLabel.setBounds (statusRow);
    area.removeFromTop (10);

    resultArea = area.removeFromTop (166);
    auto panel = resultArea.reduced (8 * px, 6 * px);
    beatTitle.setBounds (panel.removeFromTop (16));
    panel.removeFromTop (6);
    auto bpmRow = panel.removeFromTop (62);
    auto buttons = bpmRow.removeFromRight (240).withSizeKeepingCentre (240, 34);
    copyButton.setBounds (buttons.removeFromRight (88));
    buttons.removeFromRight (8);
    doubleButton.setBounds (buttons.removeFromRight (64));
    buttons.removeFromRight (8);
    halfButton.setBounds (buttons.removeFromRight (72));
    bpmArea = bpmRow;
    panel.removeFromTop (6);
    tempoHint.setBounds (panel.removeFromTop (16));
    panel.removeFromTop (4);
    trimInfo.setBounds (panel.removeFromTop (16));

    area.removeFromTop (12);
    auto tiles = area.removeFromTop (92);
    wavTile.setBounds (tiles.removeFromLeft (tiles.getWidth() / 2 - 5));
    tiles.removeFromLeft (10);
    mp3Tile.setBounds (tiles);

    area.removeFromTop (12);
    auto bottom = area.removeFromTop (36);
    trimToggle.setBounds (bottom.removeFromRight (150));
    bottom.removeFromRight (8);
    const int w = (bottom.getWidth() - 3 * 8) / 4;
    for (auto* b : { &playButton, &folderButton, &outputButton, &toolsButton })
    {
        b->setBounds (bottom.removeFromLeft (w));
        bottom.removeFromLeft (8);
    }

    rebuildBackground();
}

// =============================================================================
void KlopBeatPullerEditor::timerCallback()
{
    ++tick;
    if (tick % 45 == 0)
        refreshToolStatus();
    refresh();
    if (busy)
        repaint (spinnerArea);
}

void KlopBeatPullerEditor::refresh()
{
    const bool beatChanged = processor.pollFetcher();

    auto& fetcher = processor.getFetcher();
    const auto status = fetcher.getStatus();
    busy = fetcher.isBusy();

    pullButton.setButtonText (busy ? "Stop" : "Pull");
    progress = busy || status.state == klop::BeatFetcher::State::done ? status.progress : 0.0;

    if (busy)
        localError.clear();

    if (localError.isNotEmpty())
    {
        statusLabel.setText (localError.toUpperCase(), juce::dontSendNotification);
        statusLabel.setColour (juce::Label::textColourId, palette::red);
    }
    else if (busy || status.state != klop::BeatFetcher::State::idle)
    {
        statusLabel.setText (status.message.toUpperCase(), juce::dontSendNotification);
        statusLabel.setColour (juce::Label::textColourId,
                               status.state == klop::BeatFetcher::State::failed ? palette::red
                               : status.state == klop::BeatFetcher::State::done ? palette::green
                                                                                  : palette::dim);
    }

    const auto beat = processor.getCurrentBeat();
    const double bpm = processor.getDisplayBpm();

    beatTitle.setText (beat ? beat->title : juce::String ("PULL A BEAT TO SEE ITS TEMPO"), juce::dontSendNotification);
    beatTitle.setColour (juce::Label::textColourId, beat ? palette::text : palette::dim);

    const auto newBpmText = bpm > 0.0 ? klop::BpmDetector::formatBpm (bpm) : juce::String ("---");
    if (newBpmText != bpmText)
    {
        bpmText = newBpmText;
        repaint (bpmArea);
    }

    for (auto* b : { &halfButton, &doubleButton, &copyButton })
        b->setEnabled (bpm > 0.0);

    const double host = processor.getHostBpm();
    juce::String hint;
    auto hintColour = palette::dim;
    if (bpm > 0.0 && host > 0.0)
    {
        if (std::abs (host - bpm) < 0.01)
        {
            hint = "PROJECT TEMPO MATCHES";
            hintColour = palette::green;
        }
        else
        {
            hint = "SET FL TEMPO TO " + klop::BpmDetector::formatBpm (bpm) + "  (PROJECT IS "
                 + klop::BpmDetector::formatBpm (host) + ")";
            hintColour = palette::yellow;
        }
    }
    else if (beat && bpm <= 0.0)
        hint = "NO STEADY BEAT FOUND - SET TEMPO BY EAR";
    else if (beat && beat->bpm.confidence < 0.35)
        hint = "LOW CONFIDENCE - TRY 1/2X OR 2X";
    tempoHint.setText (hint, juce::dontSendNotification);
    tempoHint.setColour (juce::Label::textColourId, hintColour);

    juce::String trim;
    if (beat)
    {
        const int ms = juce::roundToInt (beat->startOffsetMs);
        if (ms > 0)       trim = "STARTS ON THE BEAT - TRIMMED " + juce::String (ms) + " MS";
        else if (ms < 0)  trim = "STARTS ON THE BEAT - PADDED " + juce::String (-ms) + " MS";
        else              trim = "STARTS ON THE BEAT";
    }
    trimInfo.setText (trim, juce::dontSendNotification);
    trimInfo.setColour (juce::Label::textColourId, palette::cyan);

    const bool hasAudio = beat && (beat->wavFile.existsAsFile() || beat->mp3File.existsAsFile());
    playButton.setEnabled (hasAudio);
    playButton.setButtonText (processor.isPreviewPlaying() ? "Stop" : "Play");

    if (beatChanged || tick % 15 == 0)
    {
        wavTile.repaint();
        mp3Tile.repaint();
    }
}

void KlopBeatPullerEditor::refreshToolStatus()
{
    const bool yt = processor.findYtDlp().existsAsFile();
    const bool ff = processor.findFfmpeg().existsAsFile();

    if (yt && ff)
    {
        toolsLabel.setText ("TOOLS OK", juce::dontSendNotification);
        toolsLabel.setColour (juce::Label::textColourId, palette::green);
    }
    else
    {
        juce::StringArray missing;
        if (! yt) missing.add ("YT-DLP");
        if (! ff) missing.add ("FFMPEG");
        toolsLabel.setText ("NO " + missing.joinIntoString ("+"), juce::dontSendNotification);
        toolsLabel.setColour (juce::Label::textColourId, palette::red);
    }
}

void KlopBeatPullerEditor::pullOrCancel()
{
    auto& fetcher = processor.getFetcher();
    if (fetcher.isBusy())
    {
        fetcher.cancel();
        return;
    }

    localError = processor.startPull (urlBox.getText());
    refreshToolStatus();
    refresh();
}

void KlopBeatPullerEditor::chooseFolder (const juce::String& title, juce::File start,
                                         std::function<void (const juce::File&)> onChosen)
{
    chooser = std::make_unique<juce::FileChooser> (title, start);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [onChosen = std::move (onChosen)] (const juce::FileChooser& fc)
                          {
                              const auto dir = fc.getResult();
                              if (dir.isDirectory())
                                  onChosen (dir);
                          });
}
