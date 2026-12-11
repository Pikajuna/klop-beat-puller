#include "PluginEditor.h"

using namespace pixel;

namespace
{
constexpr int px = PixelLookAndFeel::px;
constexpr int kWidth = 640;
constexpr int kHeight = 516;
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

    const auto fill = ready ? (hover ? accentDark.brighter (0.14f) : accentDark) : palette::panel;
    drawBevelBox (g, r, fill, ready ? accent : palette::panelHi, ready ? palette::ink : palette::ink,
                  palette::ink, px);

    if (ready)
        fillDither (g, r.reduced (2 * px).removeFromBottom (r.getHeight() / 3), fill, palette::night, 0.45f, px);
    else
        fillDither (g, r.reduced (2 * px), palette::panel, palette::night, 0.5f, px);

    auto content = r.reduced (8 * px, 6 * px);

    // grip arrow ">>" on the right
    auto grip = content.removeFromRight (20 * px);
    drawTextIn (g, ">>", grip, 3, juce::Justification::centred, ready ? accent : palette::line, palette::ink);

    drawTextIn (g, format, content.removeFromTop (7 * 4), 4, juce::Justification::topLeft,
                ready ? palette::white : palette::dim, palette::ink);
    content.removeFromTop (4 * px);
    drawTextIn (g, ready ? subtitle : juce::String ("NOTHING PULLED YET"), content.removeFromTop (14), 2,
                juce::Justification::topLeft, ready ? accent : palette::line, palette::ink);
    content.removeFromTop (3 * px);
    if (ready)
        drawTextIn (g, file.getFileNameWithoutExtension(), content.removeFromTop (14), 2,
                    juce::Justification::topLeft, palette::dim, palette::ink);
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
      wavTile ("WAV", "DRAG TO TRACK 1", palette::white, palette::tileWav),
      mp3Tile ("MP3", "DRAG TO TRACK 1", palette::dim,   palette::tileMp3)
{
    setLookAndFeel (&lnf);

    urlBox.placeholder = "PASTE A YOUTUBE LINK...";
    urlBox.onReturn = [this] { pullOrCancel(); };
    addAndMakeVisible (urlBox);

    for (auto* b : { &pasteButton, &pullButton, &halfButton, &doubleButton, &copyButton,
                     &relKeyButton, &sendAtButton, &playButton, &folderButton, &outputButton, &toolsButton })
    {
        b->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (*b);
    }

    // Primary CTAs: high-contrast inverted white buttons with black ink text
    pullButton.setColour (juce::TextButton::buttonColourId, palette::white);
    pullButton.setColour (juce::TextButton::textColourOffId, palette::ink);
    sendAtButton.setColour (juce::TextButton::buttonColourId, palette::white);
    sendAtButton.setColour (juce::TextButton::textColourOffId, palette::ink);
    playButton.setColour (juce::TextButton::buttonColourId, palette::tileWav);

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
            statusLabel.setColour (juce::Label::textColourId, palette::white);
        }
    };
    relKeyButton.onClick = [this] { processor.toggleRelativeKey(); refresh(); };
    relKeyButton.setTooltip ("Toggle between the detected key and its relative major / minor");
    sendAtButton.onClick = [this]
    {
        const auto key = processor.getDisplayKey();
        if (processor.sendKeyToAutoTune())
        {
            localError.clear();
            statusLabel.setText ("SENT " + klop::KeyDetector::formatDisplay (key) + " TO MIDI OUT (AUTO-TUNE LEARN SCALE)",
                                 juce::dontSendNotification);
            statusLabel.setColour (juce::Label::textColourId, palette::white);
        }
    };
    sendAtButton.setTooltip ("Send the 7 scale notes via MIDI Out to Auto-Tune Pro/Artist (match FL Wrapper MIDI ports & click Learn Scale)");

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
    setupLabel (toolsLabel, 2, palette::dim);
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

    // monochrome dithered charcoal sky
    fillDitherGradient (g, getLocalBounds(), palette::night, palette::dusk, 4);

    // subtle deterministic pixel dust in the header
    juce::Random rng (1337);
    for (int i = 0; i < 42; ++i)
    {
        const int x = rng.nextInt (getWidth() / px) * px;
        const int y = rng.nextInt (headerArea.getBottom() / px) * px;
        g.setColour (rng.nextBool() ? palette::panelHi : palette::line);
        g.fillRect (x, y, px, px);
    }

    // header brand: inverted white [KLOP] tag + crisp off-white BEAT PULLER
    const int titleScale = 4;
    const int ty = headerArea.getCentreY() - textHeight (titleScale) / 2;
    const int klopW = textWidth ("KLOP", titleScale);
    const auto badge = snap ({ headerArea.getX(), ty - 2 * px, klopW + 6 * px, textHeight (titleScale) + 4 * px }, px);
    g.setColour (palette::ink);
    g.fillRect (badge.translated (px, px));
    g.setColour (palette::white);
    g.fillRect (badge);
    drawText (g, "KLOP", badge.getX() + 3 * px, ty, titleScale, palette::ink);
    drawText (g, "BEAT PULLER", badge.getRight() + 6 * px, ty, titleScale, palette::text, palette::ink);

    // dotted pixel rule under the header
    for (int x = 0; x < getWidth(); x += 2 * px)
    {
        g.setColour ((x / (2 * px)) % 4 == 0 ? palette::dim : palette::line);
        g.fillRect (x, headerArea.getBottom() + 2 * px, px, px);
    }

    // result panel
    drawBevelBox (g, resultArea, palette::panel, palette::line, palette::ink, palette::ink, px);
    fillDither (g, resultArea.reduced (2 * px).removeFromBottom (resultArea.getHeight() / 2),
                palette::panel, palette::night, 0.40f, px);

    // vertical dotted divider separating BPM and Key columns
    for (int y = dividerArea.getY(); y < dividerArea.getBottom(); y += 2 * px)
    {
        g.setColour (palette::line);
        g.fillRect (dividerArea.getX(), y, px, px);
    }

    // subtle CRT scanlines
    g.setColour (palette::ink.withAlpha (0.20f));
    for (int y = 0; y < getHeight(); y += 2 * px)
        g.fillRect (0, y, getWidth(), 1);
}

void KlopBeatPullerEditor::paint (juce::Graphics& g)
{
    if (background.isValid())
        g.drawImageAt (background, 0, 0);
    else
        g.fillAll (palette::night);

    // big BPM readout (left column)
    const int scale = 7;
    const int bpmY = bpmArea.getCentreY() - textHeight (scale) / 2;
    const bool hasBpm = bpmText != "---";
    drawText (g, bpmText, bpmArea.getX() + 4, bpmY + 4, scale, palette::ink);
    drawText (g, bpmText, bpmArea.getX(), bpmY, scale, hasBpm ? palette::white : palette::line);
    drawText (g, "BPM", bpmArea.getX() + textWidth (bpmText, scale) + 4 * px,
              bpmY + textHeight (scale) - textHeight (3),
              3, hasBpm ? palette::dim : palette::line, palette::ink);

    // big Key & Scale readout (right column)
    const int keyY = keyArea.getCentreY() - textHeight (scale) / 2;
    const bool hasKey = keyRootText != "---";
    drawText (g, keyRootText, keyArea.getX() + 4, keyY + 4, scale, palette::ink);
    drawText (g, keyRootText, keyArea.getX(), keyY, scale, hasKey ? palette::white : palette::line);
    if (hasKey && keyModeText.isNotEmpty())
    {
        drawText (g, keyModeText, keyArea.getX() + textWidth (keyRootText, scale) + 4 * px,
                  keyY + textHeight (scale) - textHeight (3),
                  3, palette::dim, palette::ink);
    }
    else
    {
        drawText (g, "KEY", keyArea.getX() + textWidth (keyRootText, scale) + 4 * px,
                  keyY + textHeight (scale) - textHeight (3),
                  3, palette::line, palette::ink);
    }

    // busy spinner: three monochrome blocks marching
    if (busy)
    {
        const int lit = (tick / 3) % 3;
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (i == lit ? palette::white : palette::line);
            g.fillRect (spinnerArea.getX() + i * 4 * px, spinnerArea.getCentreY() - 2 * px, 3 * px, 3 * px);
        }
    }
}

void KlopBeatPullerEditor::resized()
{
    auto area = getLocalBounds().reduced (14);

    headerArea = area.removeFromTop (40);
    toolsLabel.setBounds (headerArea.withTrimmedLeft (headerArea.getWidth() - 210));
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

    resultArea = area.removeFromTop (194);
    auto panel = resultArea.reduced (8 * px, 6 * px);
    beatTitle.setBounds (panel.removeFromTop (16));
    panel.removeFromTop (8);

    // Two-column hero readout: BPM (left) | Key & Scale (right)
    auto readoutRow = panel.removeFromTop (54);
    const int leftColW = 266;
    bpmArea = readoutRow.removeFromLeft (leftColW);
    dividerArea = readoutRow.removeFromLeft (px);
    readoutRow.removeFromLeft (16);
    keyArea = readoutRow;

    panel.removeFromTop (10);

    // Compact action row aligned under BPM and Key columns
    auto controlsRow = panel.removeFromTop (32);
    auto leftControls = controlsRow.removeFromLeft (leftColW);
    halfButton.setBounds (leftControls.removeFromLeft (64));
    leftControls.removeFromLeft (6);
    doubleButton.setBounds (leftControls.removeFromLeft (56));
    leftControls.removeFromLeft (6);
    copyButton.setBounds (leftControls.removeFromLeft (76));

    controlsRow.removeFromLeft (px + 16);
    relKeyButton.setBounds (controlsRow.removeFromLeft (134));
    controlsRow.removeFromLeft (8);
    sendAtButton.setBounds (controlsRow);

    panel.removeFromTop (10);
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
        statusLabel.setText ("[!] " + localError.toUpperCase(), juce::dontSendNotification);
        statusLabel.setColour (juce::Label::textColourId, palette::white);
    }
    else if (busy || status.state != klop::BeatFetcher::State::idle)
    {
        const bool failed = status.state == klop::BeatFetcher::State::failed;
        statusLabel.setText ((failed ? "[!] " : "") + status.message.toUpperCase(), juce::dontSendNotification);
        statusLabel.setColour (juce::Label::textColourId,
                               failed ? palette::white
                               : status.state == klop::BeatFetcher::State::done ? palette::text
                                                                                : palette::dim);
    }

    const auto beat = processor.getCurrentBeat();
    const double bpm = processor.getDisplayBpm();
    const auto key = processor.getDisplayKey();

    beatTitle.setText (beat ? beat->title : juce::String ("PULL A BEAT TO SEE ITS TEMPO & KEY"), juce::dontSendNotification);
    beatTitle.setColour (juce::Label::textColourId, beat ? palette::text : palette::dim);

    const auto newBpmText = bpm > 0.0 ? klop::BpmDetector::formatBpm (bpm) : juce::String ("---");
    if (newBpmText != bpmText)
    {
        bpmText = newBpmText;
        repaint (bpmArea);
    }

    const auto newKeyRoot = key.isValid() ? klop::KeyDetector::rootDisplayName (key.rootPitchClass, key.mode)
                                          : juce::String ("---");
    const auto newKeyMode = key.isValid() ? (key.mode == klop::KeyMode::major ? juce::String ("MAJ") : juce::String ("MIN"))
                                          : juce::String();
    if (newKeyRoot != keyRootText || newKeyMode != keyModeText)
    {
        keyRootText = newKeyRoot;
        keyModeText = newKeyMode;
        repaint (keyArea);
    }

    for (auto* b : { &halfButton, &doubleButton, &copyButton })
        b->setEnabled (bpm > 0.0);

    relKeyButton.setEnabled (key.isValid());
    sendAtButton.setEnabled (key.isValid());
    if (key.isValid())
    {
        const auto rel = key.relativeKey();
        relKeyButton.setButtonText ("Rel " + klop::KeyDetector::formatDisplay (rel));
    }
    else
    {
        relKeyButton.setButtonText ("Rel Key");
    }

    const double host = processor.getHostBpm();
    juce::String hint;
    auto hintColour = palette::dim;
    if (bpm > 0.0 && host > 0.0)
    {
        if (std::abs (host - bpm) < 0.01)
        {
            hint = "PROJECT TEMPO MATCHES";
            hintColour = palette::text;
        }
        else
        {
            hint = "SET FL TEMPO TO " + klop::BpmDetector::formatBpm (bpm) + "  (PROJECT IS "
                 + klop::BpmDetector::formatBpm (host) + ")";
            hintColour = palette::white;
        }
    }
    else if (beat && bpm <= 0.0)
    {
        hint = "NO STEADY BEAT FOUND - SET TEMPO BY EAR";
        hintColour = palette::text;
    }
    else if (beat && beat->bpm.confidence < 0.35)
    {
        hint = "LOW TEMPO CONFIDENCE - TRY 1/2X OR 2X";
        hintColour = palette::text;
    }
    else if (beat && key.isValid() && beat->key.relativeMargin < 0.05)
    {
        const auto rel = key.relativeKey();
        hint = "RELATIVE KEY CLOSE - COULD ALSO BE " + klop::KeyDetector::formatDisplay (rel);
        hintColour = palette::text;
    }
    else if (beat && ! key.isValid())
    {
        hint = "NO CLEAR TONAL KEY DETECTED";
    }

    tempoHint.setText (hint, juce::dontSendNotification);
    tempoHint.setColour (juce::Label::textColourId, hintColour);

    juce::String trim;
    if (beat)
    {
        const int ms = juce::roundToInt (beat->startOffsetMs);
        if (ms > 0)       trim = "STARTS ON THE BEAT - TRIMMED " + juce::String (ms) + " MS";
        else if (ms < 0)  trim = "STARTS ON THE BEAT - PADDED " + juce::String (-ms) + " MS";
        else              trim = "STARTS ON THE BEAT";

        if (key.isValid() && std::abs (beat->key.tuningCents) >= 10.0)
        {
            const int cents = juce::roundToInt (beat->key.tuningCents);
            trim << "  |  TUNE " << (cents > 0 ? "+" : "") << cents << "C";
        }
    }
    trimInfo.setText (trim, juce::dontSendNotification);
    trimInfo.setColour (juce::Label::textColourId, palette::dim);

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
        toolsLabel.setColour (juce::Label::textColourId, palette::dim);
    }
    else
    {
        juce::StringArray missing;
        if (! yt) missing.add ("YT-DLP");
        if (! ff) missing.add ("FFMPEG");
        toolsLabel.setText ("[!] NO " + missing.joinIntoString ("+"), juce::dontSendNotification);
        toolsLabel.setColour (juce::Label::textColourId, palette::white);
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
