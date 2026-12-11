// Renders the plugin editor to PNG files, for checking the look without a DAW.
// Usage: UiSnapshot <out-dir> [wav-file mp3-file bpm trimMs title]

#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cstdio>

namespace
{
void save (juce::Component& c, const juce::File& file)
{
    const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (image, out);
    std::printf ("wrote %s\n", file.getFullPathName().toRawUTF8());
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    if (argc < 2)
    {
        std::printf ("usage: UiSnapshot <out-dir> [wav mp3 bpm trimMs title]\n");
        return 2;
    }
    const juce::File outDir (juce::String::fromUTF8 (argv[1]));
    outDir.createDirectory();

    {
        KlopBeatPullerProcessor processor;
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        save (*editor, outDir.getChildFile ("ui-empty.png"));
    }

    if (argc >= 7)
    {
        KlopBeatPullerProcessor processor;

        juce::ValueTree state ("KlopBeatPuller");
        state.setProperty ("wav", juce::String::fromUTF8 (argv[2]), nullptr);
        state.setProperty ("mp3", juce::String::fromUTF8 (argv[3]), nullptr);
        state.setProperty ("bpm", juce::String (argv[4]).getDoubleValue(), nullptr);
        state.setProperty ("confidence", 1.0, nullptr);
        state.setProperty ("keyRoot", argc >= 8 ? juce::String (argv[7]).getIntValue() : 6, nullptr); // default F#
        state.setProperty ("keyMode", argc >= 9 ? juce::String (argv[8]).getIntValue() : 0, nullptr); // default minor
        state.setProperty ("keyConfidence", 0.85, nullptr);
        state.setProperty ("keyRelativeMargin", 0.03, nullptr);
        state.setProperty ("keyTuningCents", 0.0, nullptr);
        state.setProperty ("startOffsetMs", juce::String (argv[5]).getDoubleValue(), nullptr);
        state.setProperty ("title", juce::String::fromUTF8 (argv[6]), nullptr);

        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*state.createXml(), block);
        processor.setStateInformation (block.getData(), (int) block.getSize());

        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        save (*editor, outDir.getChildFile ("ui-loaded.png"));
    }

    return 0;
}
