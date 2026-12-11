#pragma once

#include <juce_core/juce_core.h>

namespace klop::tools
{

/** %APPDATA%\KlopBeatPuller (created on demand). */
juce::File appDataDir();

/** Where finished beats land by default: <Music>\Klop Beat Puller. */
juce::File defaultOutputDir();

/**
    Looks for an executable (e.g. "yt-dlp.exe") in, in order:
      1. preferredDir (user setting, may be empty)
      2. the folder holding the plugin binary, and the .vst3 bundle's parent
      3. %APPDATA%\KlopBeatPuller\bin
      4. %LOCALAPPDATA%\Microsoft\WinGet\Links (winget installs)
      5. every folder on PATH
    Returns an empty File when not found.
*/
juce::File findTool (const juce::String& exeName, const juce::File& preferredDir);

} // namespace klop::tools
