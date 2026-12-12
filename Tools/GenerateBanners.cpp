// Generates the GitHub README hero banner (2560x840 @2x) and GitHub Social
// Preview card (1280x640) directly from the live Klop Beat Puller plugin UI
// and PixelArt visual design tokens.
//
// Usage: BannerGen [out-dir]   (defaults to ./assets)

#include "PixelArt.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <algorithm>
#include <cstdio>
#include <memory>

using namespace pixel;

namespace
{
struct BannerSpec
{
    const char* filename;
    int logicalWidth;
    int logicalHeight;
    float renderScale;       // 2.0f for @2x retina README banner, 1.0f for 1280x640 OG card
    bool roundedOuter;       // transparent rounded card for GitHub Light/Dark README compatibility
    float cornerRadius;
    int leftX;
    int mascotPxSize;
    float titleSize;
    float tagSize;
    float taglineSize;
    float taglineLeading;
    float previewScale;
    int previewRightMargin;
    int previewTopY;
    float glowCentreXRatio;
    float glowCentreYRatio;
    float glowRadius;
};

struct TempPlaceholderFiles
{
    juce::File dir;
    juce::File wav;
    juce::File mp3;

    TempPlaceholderFiles()
    {
        dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                  .getChildFile ("klop-bannergen-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        dir.createDirectory();
        wav = dir.getChildFile ("Dark Trap Type Beat [140 BPM - F#m].wav");
        mp3 = dir.getChildFile ("Dark Trap Type Beat [140 BPM - F#m].mp3");
        wav.replaceWithText ("placeholder");
        mp3.replaceWithText ("placeholder");
    }

    ~TempPlaceholderFiles()
    {
        dir.deleteRecursively();
    }
};

std::unique_ptr<juce::AudioProcessorEditor> createSampleLoadedEditor (KlopBeatPullerProcessor& processor,
                                                                      const TempPlaceholderFiles& files)
{
    juce::ValueTree state ("KlopBeatPuller");
    state.setProperty ("wav", files.wav.getFullPathName(), nullptr);
    state.setProperty ("mp3", files.mp3.getFullPathName(), nullptr);
    state.setProperty ("bpm", 140.0, nullptr);
    state.setProperty ("confidence", 1.0, nullptr);
    state.setProperty ("keyRoot", 6, nullptr);          // F#
    state.setProperty ("keyMode", 0, nullptr);          // minor
    state.setProperty ("keyConfidence", 0.85, nullptr);
    state.setProperty ("keyRelativeMargin", 0.03, nullptr);
    state.setProperty ("keyTuningCents", 0.0, nullptr);
    state.setProperty ("startOffsetMs", 370.0, nullptr);
    state.setProperty ("title", "Dark Trap Type Beat", nullptr);

    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary (*state.createXml(), block);
    processor.setStateInformation (block.getData(), (int) block.getSize());

    auto editor = std::unique_ptr<juce::AudioProcessorEditor> (processor.createEditor());

    // Visually ensure Auto-trim toggle is checked without modifying user settings on disk
    for (int i = 0; i < editor->getNumChildComponents(); ++i)
        if (auto* toggle = dynamic_cast<juce::ToggleButton*> (editor->getChildComponent (i)))
            toggle->setToggleState (true, juce::dontSendNotification);

    return editor;
}

void drawSoftShadow (juce::Graphics& g, juce::Rectangle<float> rect, float radius,
                     juce::Colour colour, int layers, float maxSpread, float offsetY)
{
    for (int i = layers; i >= 1; --i)
    {
        const float t = (float) i / (float) layers;
        const float expand = t * maxSpread;
        const float alpha = colour.getFloatAlpha() * (1.0f - t * 0.72f) / (float) layers * 2.2f;
        g.setColour (colour.withAlpha (alpha));
        g.fillRoundedRectangle (rect.expanded (expand).translated (0.0f, offsetY * t), radius + expand * 0.45f);
    }
}

juce::Image renderBanner (juce::AudioProcessorEditor& editor, const BannerSpec& spec)
{
    const int outW = juce::roundToInt ((float) spec.logicalWidth * spec.renderScale);
    const int outH = juce::roundToInt ((float) spec.logicalHeight * spec.renderScale);

    juce::Image canvas (juce::Image::ARGB, outW, outH, true);
    juce::Graphics g (canvas);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.addTransform (juce::AffineTransform::scale (spec.renderScale));

    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) spec.logicalWidth, (float) spec.logicalHeight);

    // Clip to rounded outer card when transparent corners are requested (README banner)
    juce::Path outerClip;
    if (spec.roundedOuter)
        outerClip.addRoundedRectangle (bounds, spec.cornerRadius);
    else
        outerClip.addRectangle (bounds);

    {
        juce::Graphics::ScopedSaveState clipped (g);
        g.reduceClipRegion (outerClip);

        // 1. Pure obsidian #000000 surface
        g.setColour (palette::bg);
        g.fillRect (bounds);

        // 2. Soft crimson phosphor radial glow behind the plugin showcase
        const float glowCx = (float) spec.logicalWidth * spec.glowCentreXRatio;
        const float glowCy = (float) spec.logicalHeight * spec.glowCentreYRatio;
        {
            juce::ColourGradient primaryGlow (palette::redBright.withAlpha (0.16f), glowCx, glowCy,
                                              palette::redBright.withAlpha (0.0f), glowCx + spec.glowRadius, glowCy,
                                              true);
            primaryGlow.addColour (0.38, palette::red.withAlpha (0.075f));
            primaryGlow.addColour (0.72, palette::bevelRed.withAlpha (0.025f));
            g.setGradientFill (primaryGlow);
            g.fillRect (bounds);
        }

        // Subtle secondary crimson depth accent in the lower-right corner
        {
            const float rx = (float) spec.logicalWidth * 0.94f;
            const float ry = (float) spec.logicalHeight * 0.96f;
            const float rr = spec.glowRadius * 0.72f;
            juce::ColourGradient cornerGlow (palette::redBright.withAlpha (0.11f), rx, ry,
                                             palette::redBright.withAlpha (0.0f), rx + rr, ry,
                                             true);
            cornerGlow.addColour (0.50, palette::red.withAlpha (0.035f));
            g.setGradientFill (cornerGlow);
            g.fillRect (bounds);
        }

        // 3. Faint CRT scanlines across the obsidian surface
        drawScanlines (g, bounds.toNearestInt(), 0.017f);

        // 4. Right column: live plugin editor rendered directly at target native DPI
        const float pluginW = (float) editor.getWidth() * spec.previewScale;
        const float pluginH = (float) editor.getHeight() * spec.previewScale;
        const float previewX = (float) (spec.logicalWidth - spec.previewRightMargin) - pluginW;
        const float previewY = (float) spec.previewTopY;
        const auto previewRect = juce::Rectangle<float> (previewX, previewY, pluginW, pluginH);
        const float frameRadius = 11.0f;

        // Ambient dark lift shadow + faint crimson rim halo behind the plugin window
        drawSoftShadow (g, previewRect, frameRadius, juce::Colours::black.withAlpha (0.75f), 10, 26.0f, 10.0f);
        drawSoftShadow (g, previewRect, frameRadius, palette::redBright.withAlpha (0.12f), 6, 18.0f, 2.0f);

        // Render live JUCE component snapshot at exact output pixel density
        const float snapshotScale = spec.renderScale * spec.previewScale;
        const auto uiSnap = editor.createComponentSnapshot (editor.getLocalBounds(), true, snapshotScale);

        {
            juce::Graphics::ScopedSaveState uiClip (g);
            juce::Path windowPath;
            windowPath.addRoundedRectangle (previewRect, frameRadius);
            g.reduceClipRegion (windowPath);

            g.setColour (palette::bg);
            g.fillRect (previewRect);
            g.drawImage (uiSnap, previewRect, juce::RectanglePlacement::stretchToFit);
        }

        // Crisp hairline plugin window border + top specular highlight
        {
            juce::Path borderPath;
            borderPath.addRoundedRectangle (previewRect.reduced (0.5f), frameRadius);
            juce::ColourGradient borderGrad (palette::lineStrong.brighter (0.14f), previewRect.getTopLeft(),
                                             palette::termBorder.withAlpha (0.65f), previewRect.getBottomRight(),
                                             false);
            g.setGradientFill (borderGrad);
            g.strokePath (borderPath, juce::PathStrokeType (1.0f));

            // Top inner specular sheen
            g.setColour (palette::white.withAlpha (0.09f));
            g.fillRect (previewRect.getX() + frameRadius, previewRect.getY() + 1.0f,
                        std::max (0.0f, previewRect.getWidth() - 2.0f * frameRadius), 1.0f);
        }

        // 5. Left column: pixel slime mascot + title row + ultra-minimal tagline
        const int mascotW = 14 * spec.mascotPxSize;
        const int mascotH = 10 * spec.mascotPxSize;
        const int mascotGap = (spec.logicalHeight >= 560) ? 28 : 24;
        const int taglineGap = (spec.logicalHeight >= 560) ? 18 : 14;

        const auto titleFont = sansFont (spec.titleSize, true);
        const auto tagFont = monoFont (spec.tagSize, false);
        const auto taglineFont = monoFont (spec.taglineSize, false);

        const float titleRowH = spec.titleSize * 1.06f;
        const float taglineH = spec.taglineLeading * 2.0f;
        const float groupH = (float) mascotH + (float) mascotGap + titleRowH + (float) taglineGap + taglineH;
        const float groupTop = ((float) spec.logicalHeight - groupH) * 0.5f - 4.0f;

        // Subtle crimson whisper under the mascot so it glows softly on pure black
        const int mascotGroundX = spec.leftX + mascotW / 2 + 2;
        const int mascotGroundY = juce::roundToInt (groupTop) + mascotH + 4;
        {
            const float mr = (float) mascotW * 1.45f;
            juce::ColourGradient mascotGlow (palette::redBright.withAlpha (0.09f),
                                             (float) mascotGroundX, (float) (mascotGroundY - mascotH / 2),
                                             palette::redBright.withAlpha (0.0f),
                                             (float) mascotGroundX + mr, (float) (mascotGroundY - mascotH / 2),
                                             true);
            g.setGradientFill (mascotGlow);
            g.fillEllipse ((float) mascotGroundX - mr, (float) (mascotGroundY - mascotH / 2) - mr, mr * 2.0f, mr * 2.0f);
        }

        // Draw exact 14x10 pixel slime mascot at clean idle pose (eyes open, rested)
        drawPixelMascot (g, mascotGroundX, mascotGroundY, spec.mascotPxSize, 2.25f);

        // Title row: pixel cross + "Klop Beat Puller" + "~/vst3"
        const float titleTopY = groupTop + (float) mascotH + (float) mascotGap;
        const float titleMidY = titleTopY + titleRowH * 0.50f;
        const int crossPx = 4;
        const int crossCx = spec.leftX + crossPx * 2;
        drawPixelCross (g, crossCx, juce::roundToInt (titleMidY), crossPx, palette::redBright, 1.0f);

        const float titleTextX = (float) (crossCx + crossPx * 2 + 16);
        const juce::String titleStr = "Klop Beat Puller";
        juce::GlyphArrangement titleGlyphs;
        titleGlyphs.addLineOfText (titleFont, titleStr, 0.0f, 0.0f);
        const float titleW = titleGlyphs.getBoundingBox (0, -1, true).getWidth();

        // Draw title and "~/vst3" locked to the exact same typographic baseline
        const float baselineY = titleTopY + (titleRowH + titleFont.getAscent() - titleFont.getDescent()) * 0.5f;
        g.setFont (titleFont);
        g.setColour (palette::white);
        g.drawSingleLineText (titleStr, juce::roundToInt (titleTextX), juce::roundToInt (baselineY));

        const float tagX = titleTextX + titleW + 16.0f;
        const float maxLeftRight = previewX - 28.0f;
        if (tagX + 74.0f <= maxLeftRight)
        {
            g.setFont (tagFont);
            g.setColour (palette::ink3);
            g.drawSingleLineText ("~/vst3", juce::roundToInt (tagX), juce::roundToInt (baselineY));
        }

        // Ultra-minimal 2-line monospace tagline (no pills, pure clarity)
        const float taglineY = titleTopY + titleRowH + (float) taglineGap;
        g.setFont (taglineFont);
        g.setColour (palette::ink2);

        const juce::String line1 = "YouTube to FL Studio beat puller";
        const juce::String line2 = "with BPM, key & bar-1 trim.";
        const int taglineW = juce::roundToInt (previewX - (float) spec.leftX - 24.0f);

        g.drawText (line1, spec.leftX, juce::roundToInt (taglineY), taglineW,
                    juce::roundToInt (spec.taglineLeading), juce::Justification::centredLeft, false);
        g.drawText (line2, spec.leftX, juce::roundToInt (taglineY + spec.taglineLeading), taglineW,
                    juce::roundToInt (spec.taglineLeading), juce::Justification::centredLeft, false);
    }

    // 6. Outer hairline border + subtle top inner specular highlight
    if (spec.roundedOuter)
    {
        g.setColour (palette::white.withAlpha (0.045f));
        g.fillRect (spec.cornerRadius, 1.0f,
                    std::max (0.0f, (float) spec.logicalWidth - 2.0f * spec.cornerRadius), 1.0f);

        juce::ColourGradient outerBorder (palette::line, 0.0f, 0.0f,
                                          palette::termBorder.withAlpha (0.55f), (float) spec.logicalWidth, (float) spec.logicalHeight,
                                          false);
        g.setGradientFill (outerBorder);
        g.drawRoundedRectangle (bounds.reduced (0.5f), spec.cornerRadius, 1.0f);
    }
    else
    {
        g.setColour (palette::line);
        g.drawRect (bounds.reduced (0.5f), 1.0f);
    }

    return canvas;
}

bool writePng (const juce::Image& image, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out (file);
    if (! out.openedOk())
        return false;

    juce::PNGImageFormat png;
    if (! png.writeImageToStream (image, out))
        return false;

    out.flush();
    std::printf ("wrote %s (%dx%d, %.1f KB)\n",
                 file.getFullPathName().toRawUTF8(),
                 image.getWidth(), image.getHeight(),
                 (double) file.getSize() / 1024.0);
    return true;
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    const juce::File outDir = (argc >= 2)
                                  ? juce::File (juce::String::fromUTF8 (argv[1]))
                                  : juce::File::getCurrentWorkingDirectory().getChildFile ("assets");
    outDir.createDirectory();

    TempPlaceholderFiles placeholderFiles;
    KlopBeatPullerProcessor processor;
    auto editor = createSampleLoadedEditor (processor, placeholderFiles);

    // 1. Wide README Hero Banner: 2560x840 (@2x of 1280x420 logical)
    const BannerSpec readmeBanner {
        "banner.png",
        1280, 420,
        2.0f,
        true, 16.0f,
        72,             // leftX
        5,              // mascotPxSize (70x50)
        48.0f,          // titleSize
        18.0f,          // tagSize
        17.0f,          // taglineSize
        27.0f,          // taglineLeading
        0.84f,          // previewScale -> 554x485 (clean cut right below WAV/MP3 labels, zero sliced text)
        38,             // previewRightMargin
        23,             // previewTopY
        0.77f, 0.56f,   // glowCentre
        490.0f          // glowRadius
    };

    // 2. GitHub Social Preview (OpenGraph): 1280x640 (@1x exact)
    const BannerSpec socialPreview {
        "social-preview.png",
        1280, 640,
        1.0f,
        false, 0.0f,
        72,             // leftX
        6,              // mascotPxSize (84x60)
        48.0f,          // titleSize
        18.0f,          // tagSize
        17.5f,          // taglineSize
        28.0f,          // taglineLeading
        0.98f,          // previewScale -> 647x566 (full UI including bottom bar anchored cleanly to bottom edge)
        38,             // previewRightMargin
        74,             // previewTopY
        0.74f, 0.54f,   // glowCentre
        540.0f          // glowRadius
    };

    bool ok = true;
    ok &= writePng (renderBanner (*editor, readmeBanner), outDir.getChildFile (readmeBanner.filename));
    ok &= writePng (renderBanner (*editor, socialPreview), outDir.getChildFile (socialPreview.filename));
    return ok ? 0 : 1;
}
