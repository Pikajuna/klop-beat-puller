#include "ToolLocator.h"

namespace klop::tools
{

juce::File appDataDir()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("KlopBeatPuller");
    dir.createDirectory();
    return dir;
}

juce::File defaultOutputDir()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Klop Beat Puller");
}

juce::File findTool (const juce::String& exeName, const juce::File& preferredDir)
{
    juce::Array<juce::File> dirs;

    if (preferredDir != juce::File() && preferredDir.isDirectory())
        dirs.add (preferredDir);

    // For a VST3 this is ...\Klop Beat Puller.vst3\Contents\x86_64-win\Klop Beat Puller.vst3
    const auto binary = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    dirs.add (binary.getParentDirectory());
    for (auto d = binary.getParentDirectory(); d != juce::File() && d.getParentDirectory() != d; d = d.getParentDirectory())
    {
        if (d.hasFileExtension ("vst3"))
        {
            dirs.add (d.getParentDirectory());
            break;
        }
    }

    dirs.add (appDataDir().getChildFile ("bin"));

    const auto localAppData = juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {});
    if (localAppData.isNotEmpty())
        dirs.add (juce::File (localAppData).getChildFile ("Microsoft\\WinGet\\Links"));

    juce::StringArray pathEntries;
    pathEntries.addTokens (juce::SystemStats::getEnvironmentVariable ("PATH", {}), ";", "\"");
    pathEntries.trim();
    pathEntries.removeEmptyStrings();
    for (const auto& p : pathEntries)
        if (juce::File::isAbsolutePath (p))
            dirs.add (juce::File (p));

    for (const auto& d : dirs)
    {
        const auto candidate = d.getChildFile (exeName);
        if (candidate.existsAsFile())
            return candidate;
    }

    return {};
}

} // namespace klop::tools
