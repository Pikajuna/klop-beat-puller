#include "PluginEditor.h"

#include <cmath>

using namespace pixel;

namespace
{
constexpr int kWidth = 660;
constexpr int kHeight = 578;
constexpr int kTimerHz = 30;
constexpr float kDt = 1.0f / (float) kTimerHz;

/** Draws a crisp vector musical flat sign so flat keys never depend on font coverage. */
void drawFlatGlyph (juce::Graphics& g, float x, float baselineY, float capHeight, juce::Colour colour)
{
    juce::Path p;
    const float stemX = x + 1.5f;
    const float stemTop = baselineY - capHeight * 0.92f;
    const float stemBot = baselineY - capHeight * 0.05f;
    const float bulgeW = capHeight * 0.34f;
    const float midY = baselineY - capHeight * 0.44f;

    p.startNewSubPath (stemX, stemTop);
    p.lineTo (stemX, stemBot);
    p.startNewSubPath (stemX, midY);
    p.cubicTo (stemX + bulgeW * 1.15f, midY - capHeight * 0.14f,
               stemX + bulgeW * 1.15f, stemBot - capHeight * 0.10f,
               stemX, stemBot);

    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace

// =============================================================================
DragTile::DragTile (juce::String indexTag, juce::String formatName, juce::String sub)
    : tag (std::move (indexTag)), format (std::move (formatName)), subtitle (std::move (sub))
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

bool DragTile::tickAnimation (float dtSeconds)
{
    const bool ready = currentFile().existsAsFile();
    const float target = (ready && hover && ! pressed) ? 1.0f : 0.0f;
    const float rate = 9.0f;
    if (std::abs (hoverAmt - target) > 0.002f)
    {
        hoverAmt = hoverAmt < target ? std::min (target, hoverAmt + dtSeconds * rate)
                                     : std::max (target, hoverAmt - dtSeconds * rate);
        repaint();
        return true;
    }
    if (hoverAmt != target)
    {
        hoverAmt = target;
        repaint();
        return true;
    }
    return false;
}

void DragTile::paint (juce::Graphics& g)
{
    const auto file = currentFile();
    const bool ready = file.existsAsFile();
    const float radius = 8.0f;

    // Reserve margin inside bounds for (-2,-2) hover lift and (5,5) crimson offset shadow
    auto base = getLocalBounds().toFloat().withTrimmedLeft (2.0f).withTrimmedTop (2.0f)
                                          .withTrimmedRight (5.0f).withTrimmedBottom (6.0f);

    float dx = 0.0f;
    float dy = 0.0f;
    float shOff = 3.0f;
    if (ready)
    {
        if (pressed)
        {
            dx = 2.0f;
            dy = 2.0f;
            shOff = 0.0f;
        }
        else
        {
            dx = -2.0f * hoverAmt;
            dy = -2.0f * hoverAmt;
            shOff = 3.0f + 2.0f * hoverAmt;
        }
    }

    auto card = base.translated (dx, dy);

    // Hard crimson offset shadow (3px 3px #1d0c10 -> 5px 5px #3a1820 on hover)
    if (ready && shOff > 0.2f)
    {
        g.setColour (palette::cardShadow.interpolatedWith (palette::cardShadowHover, hoverAmt));
        g.fillRoundedRectangle (card.translated (shOff, shOff), radius);
    }
    else if (! ready)
    {
        g.setColour (palette::bg.withAlpha (0.7f));
        g.fillRoundedRectangle (card.translated (2.0f, 2.0f), radius);
    }

    // Card surface & border
    const auto fillCol = ready ? palette::surface.interpolatedWith (palette::surface2, hoverAmt)
                               : palette::sunken;
    const auto borderCol = ready ? palette::lineStrong.interpolatedWith (palette::cardBorderHover, hoverAmt)
                                 : palette::line;
    drawPanel (g, card, radius, fillCol, borderCol, ready);

    auto inner = card.reduced (14.0f, 11.0f);

    // Top row: "01 // LOSSLESS" tag on left, animated ">>" arrow on right
    auto topRow = inner.removeFromTop (16.0f);
    g.setFont (monoFont (10.5f, true));
    g.setColour (ready ? palette::redBright : palette::dimCaption);
    g.drawText (tag, topRow.toNearestInt(), juce::Justification::centredLeft, false);

    const float arrowNudge = ready ? 2.0f * hoverAmt : 0.0f;
    g.setFont (monoFont (13.0f, true));
    g.setColour (ready ? palette::ink3.interpolatedWith (palette::redBright, hoverAmt) : palette::lineStrong);
    g.drawText (">>", topRow.translated (arrowNudge, -arrowNudge * 0.5f).toNearestInt(),
                juce::Justification::centredRight, false);

    inner.removeFromTop (4.0f);

    // Middle row: big format name ("WAV" / "MP3") + subtitle
    auto titleRow = inner.removeFromTop (24.0f);
    const auto fmtFont = sansFont (20.0f, true);
    g.setFont (fmtFont);
    g.setColour (ready ? palette::ink : palette::ink3);
    const float fmtW = juce::GlyphArrangement::getStringWidth (fmtFont, format);
    g.drawText (format, titleRow.toNearestInt(), juce::Justification::centredLeft, false);

    g.setFont (monoFont (10.5f, false));
    g.setColour (ready ? palette::ink2 : palette::dimCaption);
    g.drawText (ready ? subtitle : juce::String ("waiting for beat"),
                titleRow.withTrimmedLeft (fmtW + 10.0f).toNearestInt(),
                juce::Justification::centredLeft, true);

    inner.removeFromTop (4.0f);

    // Bottom caption: "// <filename>"
    g.setFont (monoFont (11.0f, false));
    g.setColour (ready ? palette::ink3 : palette::dimCaption);
    const auto caption = ready ? ("// " + file.getFileNameWithoutExtension())
                               : juce::String ("// nothing pulled yet");
    g.drawText (caption, inner.toNearestInt(), juce::Justification::centredLeft, true);
}

void DragTile::mouseEnter (const juce::MouseEvent&) { hover = true; repaint(); }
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
KlopBeatPullerEditor::KlopBeatPullerEditor (KlopBeatPullerProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      wavTile ("01 // LOSSLESS", "WAV", "drag to track 1"),
      mp3Tile ("02 // 320 KBPS", "MP3", "drag to track 1"),
      statusColour (palette::ink3),
      hintColour (palette::ink3)
{
    setLookAndFeel (&lnf);

    urlBox.placeholder = "paste a youtube link...";
    urlBox.headerTitle = "~/pull-url";
    urlBox.onReturn = [this] { pullOrCancel(); };
    addAndMakeVisible (urlBox);

    for (auto* b : { &pasteButton, &pullButton, &halfButton, &doubleButton, &copyButton,
                     &relKeyButton, &sendAtButton, &playButton, &folderButton, &outputButton, &toolsButton })
    {
        b->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (*b);
    }

    pasteButton.onClick = [this] { urlBox.setText (juce::SystemClipboard::getTextFromClipboard().trim()); };
    pullButton.onClick  = [this] { pullOrCancel(); };

    halfButton.onClick   = [this] { processor.multiplyDisplayBpm (0.5); refresh(); };
    doubleButton.onClick = [this] { processor.multiplyDisplayBpm (2.0); refresh(); };
    copyButton.onClick   = [this]
    {
        const auto bpm = processor.getDisplayBpm();
        if (bpm > 0.0)
        {
            juce::SystemClipboard::copyTextToClipboard (klop::BpmDetector::formatBpm (bpm));
            localError.clear();
            statusMessage = "copied " + klop::BpmDetector::formatBpm (bpm) + " bpm // paste into fl tempo box";
            statusColour = palette::green;
            statusIsError = false;
            statusIsSuccess = true;
            repaint (statusArea);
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
            statusMessage = "sent " + klop::KeyDetector::formatAscii (key) + " to midi out // auto-tune learn scale";
            statusColour = palette::green;
            statusIsError = false;
            statusIsSuccess = true;
            repaint (statusArea);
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

    wavTile.fileProvider = [this] { auto b = processor.getCurrentBeat(); return b ? b->wavFile : juce::File(); };
    mp3Tile.fileProvider = [this] { auto b = processor.getCurrentBeat(); return b ? b->mp3File : juce::File(); };
    addAndMakeVisible (wavTile);
    addAndMakeVisible (mp3Tile);

    setSize (kWidth, kHeight);
    refreshToolStatus();
    refresh();
    startTimerHz (kTimerHz);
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

    // Pure black canvas background
    g.fillAll (palette::bg);

    // Crisp 1px header divider
    g.setColour (palette::line);
    g.fillRect (16, headerArea.getBottom(), getWidth() - 32, 1);
}

void KlopBeatPullerEditor::paintHeader (juce::Graphics& g)
{
    // Twinkling crimson pixel cross (3.2s cycle)
    const float twinkleU = std::fmod (animSeconds, 3.2f) / 3.2f;
    const float crossAlpha = (twinkleU >= 0.89f && twinkleU <= 0.94f) ? 0.35f : 1.0f;
    drawPixelCross (g, headerArea.getX() + 7, headerArea.getCentreY() - 2, 3, palette::redBright, crossAlpha);

    // Title + subtle mono path tag
    const auto titleFont = sansFont (20.0f, true);
    g.setFont (titleFont);
    g.setColour (palette::ink);
    const juce::String title = "Klop Beat Puller";
    const int titleX = headerArea.getX() + 24;
    const int titleW = juce::roundToInt (juce::GlyphArrangement::getStringWidth (titleFont, title));
    g.drawText (title, titleX, headerArea.getY(), titleW + 6, headerArea.getHeight() - 4,
                juce::Justification::centredLeft, false);

    g.setFont (monoFont (11.0f, false));
    g.setColour (palette::ink3);
    g.drawText ("~/vst3", titleX + titleW + 10, headerArea.getY() + 2, 90, headerArea.getHeight() - 4,
                juce::Justification::centredLeft, false);

    // Right status pill: sized cleanly to text, pulsing green dot for TOOLS OK
    const auto pillFont = monoFont (10.5f, true);
    const int pillW = std::max (96, juce::roundToInt (juce::GlyphArrangement::getStringWidth (pillFont, toolsStatusText)) + 36);
    auto pill = toolsBadgeArea.withSizeKeepingCentre (pillW, 26).withRightX (headerArea.getRight()).toFloat();
    const auto pillBg     = toolsOk ? palette::greenBg     : palette::dangerBg;
    const auto pillBorder = toolsOk ? palette::greenBorder : palette::dangerBorder;
    const auto pillText   = toolsOk ? palette::green       : palette::dangerText;

    g.setColour (pillBg);
    g.fillRoundedRectangle (pill, 4.0f);
    g.setColour (pillBorder);
    g.drawRoundedRectangle (pill.reduced (0.5f), 4.0f, 1.0f);

    const float heartbeat = std::fmod (animSeconds, 2.0f) / 2.0f;
    drawStatusSquare (g, (int) pill.getX() + 13, (int) pill.getCentreY(),
                      toolsOk ? palette::green : palette::redBright, toolsOk, heartbeat);

    g.setFont (pillFont);
    g.setColour (pillText);
    g.drawText (toolsStatusText, pill.withTrimmedLeft (24.0f).withTrimmedRight (10.0f).toNearestInt(),
                juce::Justification::centredLeft, false);
}

void KlopBeatPullerEditor::paintStatusLine (juce::Graphics& g)
{
    auto r = statusArea;
    if (busy)
    {
        // Pulsing crimson status dot while job is running
        const float pulse = std::fmod (animSeconds * 1.4f, 1.0f);
        drawStatusSquare (g, r.getX() + 5, r.getCentreY(), palette::redBright, true, pulse);
        r = r.withTrimmedLeft (16);
    }
    else if (statusIsError)
    {
        drawStatusSquare (g, r.getX() + 5, r.getCentreY(), palette::redBright, false, 0.0f);
        r = r.withTrimmedLeft (16);
    }
    else if (statusIsSuccess)
    {
        drawStatusSquare (g, r.getX() + 5, r.getCentreY(), palette::green, false, 0.0f);
        r = r.withTrimmedLeft (16);
    }

    g.setFont (monoFont (11.5f, statusIsError));
    g.setColour (statusColour);
    g.drawText (statusMessage, r, juce::Justification::centredLeft, true);
}

void KlopBeatPullerEditor::paintHeroKey (juce::Graphics& g, juce::Rectangle<int> area)
{
    const bool hasKey = keyRootText != "---";
    const auto bigFont = monoFont (40.0f, true);
    g.setFont (bigFont);

    const bool hasFlat = hasKey && keyRootText.endsWithChar (0x266d);
    const juce::String baseText = hasFlat ? keyRootText.dropLastCharacters (1) : keyRootText;
    const float baseW = juce::GlyphArrangement::getStringWidth (bigFont, baseText);

    if (hasKey)
    {
        g.setColour (palette::white.withAlpha (0.10f));
        g.drawText (baseText, area.translated (0, 1), juce::Justification::centredLeft, false);
    }

    g.setColour (hasKey ? palette::ink : palette::lineStrong);
    g.drawText (baseText, area, juce::Justification::centredLeft, false);

    float afterRootX = (float) area.getX() + baseW;
    if (hasFlat)
    {
        drawFlatGlyph (g, afterRootX + 1.0f, (float) area.getCentreY() + 13.0f, 22.0f, palette::ink);
        afterRootX += 14.0f;
    }

    // Mode pill badge next to root ("MIN" / "MAJ" or muted "KEY")
    const juce::String badgeText = (hasKey && keyModeText.isNotEmpty()) ? keyModeText : juce::String ("KEY");
    const auto badgeRect = juce::Rectangle<float> (afterRootX + 10.0f, (float) area.getCentreY() - 9.0f, 44.0f, 22.0f);
    if (hasKey)
    {
        drawTerminalBadge (g, badgeRect, badgeText, palette::termBg, palette::termBorder, palette::termFg, 11.5f);
    }
    else
    {
        drawTerminalBadge (g, badgeRect, badgeText, palette::surface, palette::line, palette::ink3, 11.5f);
    }
}

void KlopBeatPullerEditor::paintReadoutPanel (juce::Graphics& g)
{
    const float radius = 12.0f;
    auto outer = panelArea.toFloat();

    // Subtle elevation drop shadow
    g.setColour (palette::bg.withAlpha (0.85f));
    g.fillRoundedRectangle (outer.translated (0.0f, 2.0f), radius);

    {
        juce::Graphics::ScopedSaveState clipSave (g);
        juce::Path clip;
        clip.addRoundedRectangle (outer, radius);
        g.reduceClipRegion (clip);

        // Sunken base fill
        g.setColour (palette::sunken);
        g.fillRect (outer);

        // Terminal title bar
        g.setColour (palette::surface);
        g.fillRect (panelBarArea);
        g.setColour (palette::line);
        g.fillRect (panelBarArea.getX(), panelBarArea.getBottom() - 1, panelBarArea.getWidth(), 1);

        drawTerminalDots (g, panelBarArea.getX() + 14, panelBarArea.getCentreY(), hasBeat || busy);

        g.setFont (monoFont (10.5f, true));
        g.setColour (palette::ink3);
        g.drawText ("BEAT ANALYSIS", panelBarArea.getX() + 50, panelBarArea.getY(), 116, panelBarArea.getHeight(),
                    juce::Justification::centredLeft, false);

        // Right-aligned beat title (or idle status)
        g.setFont (monoFont (11.0f, hasBeat));
        g.setColour (hasBeat ? palette::ink : palette::dimCaption);
        const auto titleStr = hasBeat ? beatTitleText : juce::String ("// idle - waiting for beat");
        g.drawText (titleStr, panelBarArea.withTrimmedLeft (170).withTrimmedRight (14),
                    juce::Justification::centredRight, true);

        if (! hasBeat)
        {
            // ---- Empty / Idle State with Pixel Slime Mascot -----------------
            drawScanlines (g, panelBodyArea, 0.018f);

            const int groundY = mascotArea.getBottom() - 4;
            const int groundLeft = panelBodyArea.getX() + 54;
            const int groundRight = panelBodyArea.getRight() - 54;

            // Dotted dark-crimson pixel ground strip
            g.setColour (juce::Colour (0xff2a1418));
            for (int x = groundLeft; x < groundRight; x += 8)
                g.fillRect (x, groundY, 4, 3);
            g.setColour (juce::Colour (0xff1a0d10));
            for (int x = groundLeft + 4; x < groundRight - 12; x += 24)
                g.fillRect (x, groundY + 7, 12, 2);

            drawPixelMascot (g, mascotArea.getCentreX(), groundY, 4, animSeconds);

            // Clean terminal idle prompt below the mascot
            auto promptRect = juce::Rectangle<int> (panelBodyArea.getX() + 20, groundY + 18,
                                                    panelBodyArea.getWidth() - 40, 20);
            const auto promptFont = monoFont (12.5f, true);
            const juce::String promptText = "PASTE A LINK TO PULL TEMPO & KEY";
            const int pw = juce::roundToInt (juce::GlyphArrangement::getStringWidth (promptFont, promptText));
            const int pxStart = promptRect.getCentreX() - (pw + 16) / 2;

            drawPixelChevron (g, pxStart, promptRect.getCentreY(), 2, palette::redBright);
            g.setFont (promptFont);
            g.setColour (palette::ink);
            g.drawText (promptText, pxStart + 14, promptRect.getY(), pw + 8, promptRect.getHeight(),
                        juce::Justification::centredLeft, false);

            auto subRect = promptRect.translated (0, 22);
            g.setFont (monoFont (11.0f, false));
            g.setColour (palette::dimCaption);
            g.drawText ("// auto-trims silence to bar 1  -  wav + 320k mp3  -  midi scale out",
                        subRect, juce::Justification::centred, false);
        }
        else
        {
            // ---- Loaded State: Two-column readout strip ---------------------
            // Vertical 1px hairline divider between BPM and KEY cells
            g.setColour (palette::line);
            g.fillRect (bpmCellArea.getRight(), bpmCellArea.getY(), 1, bpmCellArea.getHeight());

            // Left cell: > TEMPO / BPM
            auto leftPad = bpmCellArea.reduced (18, 12);
            auto bpmHeader = leftPad.removeFromTop (16);
            drawPixelChevron (g, bpmHeader.getX(), bpmHeader.getCentreY(), 2, palette::redBright);
            g.setFont (monoFont (10.5f, true));
            g.setColour (palette::ink3);
            g.drawText ("TEMPO / BPM", bpmHeader.withTrimmedLeft (12), juce::Justification::centredLeft, false);

            auto bpmHero = leftPad.removeFromTop (52);
            const bool hasBpm = bpmText != "---";
            const auto bigFont = monoFont (40.0f, true);
            g.setFont (bigFont);
            if (hasBpm)
            {
                g.setColour (palette::white.withAlpha (0.10f));
                g.drawText (bpmText, bpmHero.translated (0, 1), juce::Justification::centredLeft, false);
            }
            g.setColour (hasBpm ? palette::ink : palette::lineStrong);
            g.drawText (bpmText, bpmHero, juce::Justification::centredLeft, false);

            const float bpmW = juce::GlyphArrangement::getStringWidth (bigFont, bpmText);
            drawTerminalBadge (g, { (float) bpmHero.getX() + bpmW + 10.0f, (float) bpmHero.getCentreY() - 9.0f, 44.0f, 22.0f },
                               "BPM", palette::surface, palette::lineStrong, hasBpm ? palette::ink2 : palette::ink3, 11.5f);

            // Right cell: > KEY & SCALE
            auto rightPad = keyCellArea.reduced (18, 12);
            auto keyHeader = rightPad.removeFromTop (16);
            drawPixelChevron (g, keyHeader.getX(), keyHeader.getCentreY(), 2, palette::redBright);
            g.setFont (monoFont (10.5f, true));
            g.setColour (palette::ink3);
            g.drawText ("KEY & SCALE", keyHeader.withTrimmedLeft (12), juce::Justification::centredLeft, false);

            auto keyHero = rightPad.removeFromTop (52);
            paintHeroKey (g, keyHero);

            // Footer strip inside the panel
            g.setColour (palette::surface);
            g.fillRect (panelFooterArea);
            g.setColour (palette::lineSoft);
            g.fillRect (panelFooterArea.getX(), panelFooterArea.getY(), panelFooterArea.getWidth(), 1);

            auto foot = panelFooterArea.reduced (16, 0);
            g.setFont (monoFont (11.0f, false));
            if (hintText.isNotEmpty())
            {
                g.setColour (palette::lineStrong);
                g.drawText ("//", foot.getX(), foot.getY(), 18, foot.getHeight(), juce::Justification::centredLeft, false);
                g.setColour (hintColour);
                g.drawText (hintText, foot.withTrimmedLeft (20).withTrimmedRight (210),
                            juce::Justification::centredLeft, true);
            }
            if (trimText.isNotEmpty())
            {
                g.setColour (palette::dimCaption);
                g.drawText ("// " + trimText, foot.withTrimmedLeft (foot.getWidth() - 220),
                            juce::Justification::centredRight, true);
            }
        }
    }

    // Top specular highlight + outer hairline border
    g.setColour (palette::white.withAlpha (0.035f));
    g.fillRect (outer.getX() + radius, outer.getY() + 1.0f, outer.getWidth() - 2.0f * radius, 1.0f);
    g.setColour (palette::line);
    g.drawRoundedRectangle (outer.reduced (0.5f), radius, 1.0f);
}

void KlopBeatPullerEditor::paint (juce::Graphics& g)
{
    if (background.isValid())
        g.drawImageAt (background, 0, 0);
    else
        g.fillAll (palette::bg);

    paintHeader (g);
    paintStatusLine (g);
    paintReadoutPanel (g);
}

// =============================================================================
void KlopBeatPullerEditor::resized()
{
    auto area = getLocalBounds().reduced (16);

    // 1. Header bar (42px)
    headerArea = area.removeFromTop (42);
    toolsBadgeArea = headerArea.withTrimmedLeft (headerArea.getWidth() - 160)
                               .withSizeKeepingCentre (156, 26)
                               .withRightX (headerArea.getRight());
    area.removeFromTop (14);

    // 2. Mini-terminal URL row (58px)
    auto urlRow = area.removeFromTop (58);
    auto pullCol = urlRow.removeFromRight (106);
    pullButton.setBounds (pullCol.removeFromBottom (40));
    urlRow.removeFromRight (8);
    auto pasteCol = urlRow.removeFromRight (96);
    pasteButton.setBounds (pasteCol.removeFromBottom (40));
    urlRow.removeFromRight (8);
    urlBox.setBounds (urlRow);

    // 3. Progress bar + status line
    area.removeFromTop (10);
    progressBar.setBounds (area.removeFromTop (10));
    area.removeFromTop (6);
    statusArea = area.removeFromTop (18);
    area.removeFromTop (12);

    // 4. Beat Analysis Panel (212px)
    panelArea = area.removeFromTop (212);
    auto inner = panelArea;
    panelBarArea = inner.removeFromTop (28);
    panelBodyArea = inner;
    mascotArea = panelBodyArea.withTrimmedTop (14).withHeight (92);

    auto cells = panelBodyArea;
    panelFooterArea = cells.removeFromBottom (32);
    const int leftW = cells.getWidth() / 2;
    bpmCellArea = cells.removeFromLeft (leftW);
    cells.removeFromLeft (1);
    keyCellArea = cells;

    // Action buttons inside left/right cells (positioned below hero readouts)
    auto leftBtns = bpmCellArea.reduced (18, 12).withTrimmedTop (76).withHeight (34);
    halfButton.setBounds (leftBtns.removeFromLeft (60));
    leftBtns.removeFromLeft (6);
    doubleButton.setBounds (leftBtns.removeFromLeft (54));
    leftBtns.removeFromLeft (6);
    copyButton.setBounds (leftBtns.removeFromLeft (72));

    auto rightBtns = keyCellArea.reduced (18, 12).withTrimmedTop (76).withHeight (34);
    relKeyButton.setBounds (rightBtns.removeFromLeft (106));
    rightBtns.removeFromLeft (8);
    sendAtButton.setBounds (rightBtns.removeFromLeft (162));

    // 5. WAV / MP3 drag cards (104px); expand by shadow margin so card edges align flush
    area.removeFromTop (14);
    auto tiles = area.removeFromTop (104).withTrimmedLeft (-2).withTrimmedRight (-5);
    wavTile.setBounds (tiles.removeFromLeft (tiles.getWidth() / 2 - 2));
    tiles.removeFromLeft (4);
    mp3Tile.setBounds (tiles);

    // 6. Bottom utility bar (38px)
    area.removeFromTop (14);
    auto bottom = area.removeFromTop (38);
    trimToggle.setBounds (bottom.removeFromRight (126));
    bottom.removeFromRight (12);
    const int btnW = (bottom.getWidth() - 3 * 8) / 4;
    for (auto* b : { &playButton, &folderButton, &outputButton, &toolsButton })
    {
        b->setBounds (bottom.removeFromLeft (btnW));
        bottom.removeFromLeft (8);
    }

    rebuildBackground();
}

// =============================================================================
void KlopBeatPullerEditor::timerCallback()
{
    ++tick;
    animSeconds += kDt;

    if (tick % (kTimerHz * 3) == 0)
        refreshToolStatus();

    refresh();

    // Advance smooth button hover sweeps, carets, and busy stripes
    for (auto* b : { &pasteButton, &pullButton, &halfButton, &doubleButton, &copyButton,
                     &relKeyButton, &sendAtButton, &playButton, &folderButton, &outputButton, &toolsButton })
        b->tickAnimation (kDt, tick);

    wavTile.tickAnimation (kDt);
    mp3Tile.tickAnimation (kDt);

    // Lightweight targeted repaints for live micro-animations
    repaint (headerArea); // twinkling cross + pulsing Tools OK dot
    if (busy)
        repaint (statusArea);
    if (! hasBeat)
        repaint (mascotArea);
}

void KlopBeatPullerEditor::refresh()
{
    const bool beatChanged = processor.pollFetcher();

    auto& fetcher = processor.getFetcher();
    const auto status = fetcher.getStatus();
    busy = fetcher.isBusy();

    pullButton.setButtonText (busy ? "Stop" : "Pull");
    pullButton.setStyle (busy ? TerminalButton::Style::danger : TerminalButton::Style::primary);
    pullButton.setBusy (busy);

    progress = busy || status.state == klop::BeatFetcher::State::done ? status.progress : 0.0;

    if (busy)
        localError.clear();

    juce::String nextStatus = statusMessage;
    juce::Colour nextStatusCol = statusColour;
    bool nextErr = statusIsError;
    bool nextOk = statusIsSuccess;

    if (localError.isNotEmpty())
    {
        nextStatus = localError.toLowerCase();
        nextStatusCol = palette::dangerText;
        nextErr = true;
        nextOk = false;
    }
    else if (busy || status.state != klop::BeatFetcher::State::idle)
    {
        const bool failed = status.state == klop::BeatFetcher::State::failed;
        const bool done = status.state == klop::BeatFetcher::State::done;
        nextStatus = status.message.toLowerCase();
        nextStatusCol = failed ? palette::dangerText : (done ? palette::green : palette::ink2);
        nextErr = failed;
        nextOk = done;
    }

    if (nextStatus != statusMessage || nextStatusCol != statusColour || nextErr != statusIsError || nextOk != statusIsSuccess)
    {
        statusMessage = nextStatus;
        statusColour = nextStatusCol;
        statusIsError = nextErr;
        statusIsSuccess = nextOk;
        repaint (statusArea);
    }

    const auto beat = processor.getCurrentBeat();
    const bool nowHasBeat = beat.has_value();
    const double bpm = processor.getDisplayBpm();
    const auto key = processor.getDisplayKey();

    if (nowHasBeat != hasBeat)
    {
        hasBeat = nowHasBeat;
        for (auto* b : { &halfButton, &doubleButton, &copyButton, &relKeyButton, &sendAtButton })
            b->setVisible (hasBeat);
        repaint (panelArea);
    }
    else if (! hasBeat)
    {
        for (auto* b : { &halfButton, &doubleButton, &copyButton, &relKeyButton, &sendAtButton })
            if (b->isVisible())
                b->setVisible (false);
    }

    const auto newTitle = beat ? beat->title : juce::String();
    const auto newBpmText = bpm > 0.0 ? klop::BpmDetector::formatBpm (bpm) : juce::String ("---");
    const auto newKeyRoot = key.isValid() ? klop::KeyDetector::rootDisplayName (key.rootPitchClass, key.mode)
                                          : juce::String ("---");
    const auto newKeyMode = key.isValid() ? (key.mode == klop::KeyMode::major ? juce::String ("MAJ") : juce::String ("MIN"))
                                          : juce::String();

    for (auto* b : { &halfButton, &doubleButton, &copyButton })
        b->setEnabled (bpm > 0.0);

    relKeyButton.setEnabled (key.isValid());
    sendAtButton.setEnabled (key.isValid());
    if (key.isValid())
    {
        const auto rel = key.relativeKey();
        relKeyButton.setButtonText ("Rel " + klop::KeyDetector::formatAscii (rel));
    }
    else
    {
        relKeyButton.setButtonText ("Rel Key");
    }

    const double host = processor.getHostBpm();
    juce::String newHint;
    auto newHintCol = palette::ink3;
    if (bpm > 0.0 && host > 0.0)
    {
        if (std::abs (host - bpm) < 0.01)
        {
            newHint = "project tempo matches";
            newHintCol = palette::green;
        }
        else
        {
            newHint = "set fl tempo to " + klop::BpmDetector::formatBpm (bpm)
                    + " (project is " + klop::BpmDetector::formatBpm (host) + ")";
            newHintCol = palette::termFg;
        }
    }
    else if (beat && bpm <= 0.0)
    {
        newHint = "no steady beat found - set tempo by ear";
        newHintCol = palette::amber;
    }
    else if (beat && beat->bpm.confidence < 0.35)
    {
        newHint = "low tempo confidence - try 1/2x or 2x";
        newHintCol = palette::amber;
    }
    else if (beat && key.isValid() && beat->key.relativeMargin < 0.05)
    {
        const auto rel = key.relativeKey();
        newHint = "relative key close - could also be " + klop::KeyDetector::formatAscii (rel);
        newHintCol = palette::amber;
    }
    else if (beat && ! key.isValid())
    {
        newHint = "no clear tonal key detected";
        newHintCol = palette::ink3;
    }
    else if (beat)
    {
        newHint = "ready to drag onto playlist track 1";
        newHintCol = palette::ink2;
    }

    juce::String newTrim;
    if (beat)
    {
        const int ms = juce::roundToInt (beat->startOffsetMs);
        if (ms > 0)       newTrim = "trimmed " + juce::String (ms) + " ms";
        else if (ms < 0)  newTrim = "padded " + juce::String (-ms) + " ms";
        else              newTrim = "starts on beat";

        if (key.isValid() && std::abs (beat->key.tuningCents) >= 10.0)
        {
            const int cents = juce::roundToInt (beat->key.tuningCents);
            newTrim << " | " << (cents > 0 ? "+" : "") << cents << "c";
        }
    }

    if (newTitle != beatTitleText || newBpmText != bpmText || newKeyRoot != keyRootText
        || newKeyMode != keyModeText || newHint != hintText || newHintCol != hintColour || newTrim != trimText)
    {
        beatTitleText = newTitle;
        bpmText = newBpmText;
        keyRootText = newKeyRoot;
        keyModeText = newKeyMode;
        hintText = newHint;
        hintColour = newHintCol;
        trimText = newTrim;
        repaint (panelArea);
    }

    const bool hasAudio = beat && (beat->wavFile.existsAsFile() || beat->mp3File.existsAsFile());
    const bool playing = processor.isPreviewPlaying();
    playButton.setEnabled (hasAudio);
    playButton.setButtonText (playing ? "Stop" : "Play");
    playButton.setStyle (playing ? TerminalButton::Style::primary : TerminalButton::Style::secondary);

    if (beatChanged || tick % kTimerHz == 0)
    {
        wavTile.repaint();
        mp3Tile.repaint();
    }
}

void KlopBeatPullerEditor::refreshToolStatus()
{
    const bool yt = processor.findYtDlp().existsAsFile();
    const bool ff = processor.findFfmpeg().existsAsFile();

    const bool nextOk = yt && ff;
    juce::String nextText;
    if (nextOk)
    {
        nextText = "TOOLS OK";
    }
    else
    {
        juce::StringArray missing;
        if (! yt) missing.add ("YT-DLP");
        if (! ff) missing.add ("FFMPEG");
        nextText = "NO " + missing.joinIntoString ("+");
    }

    if (nextOk != toolsOk || nextText != toolsStatusText)
    {
        toolsOk = nextOk;
        toolsStatusText = nextText;
        repaint (headerArea);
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
