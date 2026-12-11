#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ToolLocator.h"

namespace
{
juce::PropertiesFile::Options settingsOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "settings";
    o.filenameSuffix = ".xml";
    o.folderName = "KlopBeatPuller";
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    return o;
}
} // namespace

KlopBeatPullerProcessor::KlopBeatPullerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    formatManager.registerBasicFormats();
    settings = std::make_unique<juce::PropertiesFile> (settingsOptions());
}

KlopBeatPullerProcessor::~KlopBeatPullerProcessor()
{
    transport.setSource (nullptr);
}

// =============================================================================
void KlopBeatPullerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    midiBurst.stepSamples = std::max<juce::int64> (1, (juce::int64) std::llround (currentSampleRate * 0.025));
    midiBurst.holdSamples = std::max<juce::int64> (1, (juce::int64) std::llround (currentSampleRate * 0.080));
    transport.prepareToPlay (samplesPerBlock, sampleRate);
}

void KlopBeatPullerProcessor::releaseResources()
{
    midiBurst.active = false;
    transport.releaseResources();
}

bool KlopBeatPullerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void KlopBeatPullerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();

    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto bpm = pos->getBpm())
                hostBpm.store (*bpm);

    buffer.clear();
    transport.getNextAudioBlock (juce::AudioSourceChannelInfo (buffer));

    // ---- MIDI scale burst output (Send to Auto-Tune) ------------------------
    const int numSamples = buffer.getNumSamples();
    const auto token = pendingMidiScaleToken.load (std::memory_order_acquire);
    if (token != 0 && token != midiBurst.lastToken)
    {
        // End any still-sounding notes from an overlapping trigger so notes never stick.
        if (midiBurst.active)
        {
            for (size_t i = 0; i < 7; ++i)
                if (midiBurst.onSent[i] && ! midiBurst.offSent[i])
                    midi.addEvent (juce::MidiMessage::noteOff (1, midiBurst.notes[i]), 0);
        }

        klop::KeyResult key;
        key.rootPitchClass = (int) (token & 0x0Fu);
        key.mode = ((token >> 4) & 0x01u) != 0 ? klop::KeyMode::major : klop::KeyMode::minor;

        midiBurst.lastToken = token;
        midiBurst.notes = klop::KeyDetector::scaleMidiNotes (key, 48);
        midiBurst.onSent.fill (false);
        midiBurst.offSent.fill (false);
        midiBurst.elapsedSamples = 0;
        midiBurst.active = key.isValid();
    }

    if (midiBurst.active && numSamples > 0)
    {
        const juce::int64 blockStart = midiBurst.elapsedSamples;
        const juce::int64 blockEnd = blockStart + numSamples;
        bool anyRemaining = false;

        for (size_t i = 0; i < 7; ++i)
        {
            const juce::int64 onAt = (juce::int64) i * midiBurst.stepSamples;
            const juce::int64 offAt = onAt + midiBurst.holdSamples;

            if (! midiBurst.onSent[i] && onAt < blockEnd)
            {
                const int offset = (int) juce::jlimit<juce::int64> (0, numSamples - 1, onAt - blockStart);
                midi.addEvent (juce::MidiMessage::noteOn (1, midiBurst.notes[i], (juce::uint8) 100), offset);
                midiBurst.onSent[i] = true;
            }

            if (midiBurst.onSent[i] && ! midiBurst.offSent[i] && offAt < blockEnd)
            {
                const int offset = (int) juce::jlimit<juce::int64> (0, numSamples - 1, offAt - blockStart);
                midi.addEvent (juce::MidiMessage::noteOff (1, midiBurst.notes[i]), offset);
                midiBurst.offSent[i] = true;
            }

            if (! midiBurst.offSent[i])
                anyRemaining = true;
        }

        midiBurst.elapsedSamples = blockEnd;
        if (! anyRemaining)
            midiBurst.active = false;
    }
}

juce::AudioProcessorEditor* KlopBeatPullerProcessor::createEditor()
{
    return new KlopBeatPullerEditor (*this);
}

// =============================================================================
juce::String KlopBeatPullerProcessor::startPull (const juce::String& url)
{
    klop::BeatFetcher::Config config;
    config.ytDlp = findYtDlp();
    config.ffmpeg = findFfmpeg();
    config.outputDir = getOutputDir();
    config.autoTrim = getAutoTrim();
    return fetcher.start (url, config);
}

bool KlopBeatPullerProcessor::pollFetcher()
{
    if (previewNeedsReload.exchange (false))
    {
        if (auto beat = getCurrentBeat())
            loadPreviewFile (beat->wavFile.existsAsFile() ? beat->wavFile : beat->mp3File);
        return true;
    }

    const auto status = fetcher.getStatus();
    if (status.resultVersion == seenResultVersion)
        return false;

    seenResultVersion = status.resultVersion;
    if (auto result = fetcher.getLatestResult())
    {
        setCurrentBeat (*result, 1.0);
        return true;
    }
    return false;
}

void KlopBeatPullerProcessor::setCurrentBeat (const klop::FetchResult& result, double multiplier)
{
    {
        const juce::ScopedLock sl (beatLock);
        currentBeat = result;
        bpmMultiplier = multiplier;
        useRelativeKey = false;
    }
    loadPreviewFile (result.wavFile.existsAsFile() ? result.wavFile : result.mp3File);
}

std::optional<klop::FetchResult> KlopBeatPullerProcessor::getCurrentBeat() const
{
    const juce::ScopedLock sl (beatLock);
    return currentBeat;
}

double KlopBeatPullerProcessor::getDisplayBpm() const
{
    const juce::ScopedLock sl (beatLock);
    return currentBeat && currentBeat->bpm.isValid() ? currentBeat->bpm.bpm * bpmMultiplier : 0.0;
}

void KlopBeatPullerProcessor::multiplyDisplayBpm (double factor)
{
    const juce::ScopedLock sl (beatLock);
    if (! currentBeat || ! currentBeat->bpm.isValid())
        return;

    const double next = currentBeat->bpm.bpm * bpmMultiplier * factor;
    if (next >= 30.0 && next <= 400.0)
        bpmMultiplier *= factor;
}

klop::KeyResult KlopBeatPullerProcessor::getDisplayKey() const
{
    const juce::ScopedLock sl (beatLock);
    if (! currentBeat || ! currentBeat->key.isValid())
        return {};
    return useRelativeKey ? currentBeat->key.relativeKey() : currentBeat->key;
}

bool KlopBeatPullerProcessor::isUsingRelativeKey() const
{
    const juce::ScopedLock sl (beatLock);
    return useRelativeKey;
}

void KlopBeatPullerProcessor::toggleRelativeKey()
{
    const juce::ScopedLock sl (beatLock);
    if (currentBeat && currentBeat->key.isValid())
        useRelativeKey = ! useRelativeKey;
}

bool KlopBeatPullerProcessor::sendKeyToAutoTune()
{
    const auto key = getDisplayKey();
    if (! key.isValid())
        return false;

    ++midiSendCounter;
    if (midiSendCounter == 0)
        ++midiSendCounter;

    const juce::uint32 token = (midiSendCounter << 8)
                             | ((key.mode == klop::KeyMode::major ? 1u : 0u) << 4)
                             | ((juce::uint32) key.rootPitchClass & 0x0Fu);
    pendingMidiScaleToken.store (token, std::memory_order_release);
    return true;
}

// =============================================================================
void KlopBeatPullerProcessor::loadPreviewFile (const juce::File& file)
{
    transport.stop();

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
    {
        transport.setSource (nullptr);
        readerSource.reset();
        return;
    }

    const double fileRate = reader->sampleRate;
    auto source = std::make_unique<juce::AudioFormatReaderSource> (reader.release(), true);
    transport.setSource (source.get(), 0, nullptr, fileRate);
    readerSource = std::move (source);
}

void KlopBeatPullerProcessor::togglePreview()
{
    if (readerSource == nullptr)
        return;

    if (transport.isPlaying())
    {
        transport.stop();
    }
    else
    {
        if (transport.hasStreamFinished())
            transport.setPosition (0.0);
        transport.start();
    }
}

// =============================================================================
void KlopBeatPullerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("KlopBeatPuller");
    {
        const juce::ScopedLock sl (beatLock);
        if (currentBeat)
        {
            state.setProperty ("title", currentBeat->title, nullptr);
            state.setProperty ("url", currentBeat->sourceUrl, nullptr);
            state.setProperty ("wav", currentBeat->wavFile.getFullPathName(), nullptr);
            state.setProperty ("mp3", currentBeat->mp3File.getFullPathName(), nullptr);
            state.setProperty ("bpm", currentBeat->bpm.bpm, nullptr);
            state.setProperty ("rawBpm", currentBeat->bpm.rawBpm, nullptr);
            state.setProperty ("confidence", currentBeat->bpm.confidence, nullptr);
            state.setProperty ("multiplier", bpmMultiplier, nullptr);
            state.setProperty ("keyRoot", currentBeat->key.rootPitchClass, nullptr);
            state.setProperty ("keyMode", (int) currentBeat->key.mode, nullptr);
            state.setProperty ("keyConfidence", currentBeat->key.confidence, nullptr);
            state.setProperty ("keyRelativeMargin", currentBeat->key.relativeMargin, nullptr);
            state.setProperty ("keyTuningCents", currentBeat->key.tuningCents, nullptr);
            state.setProperty ("useRelativeKey", useRelativeKey, nullptr);
            state.setProperty ("startOffsetMs", currentBeat->startOffsetMs, nullptr);
        }
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void KlopBeatPullerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    const auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid() || ! state.hasProperty ("wav"))
        return;

    klop::FetchResult r;
    r.title = state["title"].toString();
    r.sourceUrl = state["url"].toString();
    r.wavFile = juce::File (state["wav"].toString());
    r.mp3File = juce::File (state["mp3"].toString());
    r.bpm.bpm = (double) state["bpm"];
    r.bpm.rawBpm = (double) state["rawBpm"];
    r.bpm.confidence = (double) state["confidence"];
    r.key.rootPitchClass = (int) state.getProperty ("keyRoot", -1);
    r.key.mode = (int) state.getProperty ("keyMode", 0) == 1 ? klop::KeyMode::major : klop::KeyMode::minor;
    r.key.confidence = (double) state.getProperty ("keyConfidence", 0.0);
    r.key.relativeMargin = (double) state.getProperty ("keyRelativeMargin", 0.0);
    r.key.tuningCents = (double) state.getProperty ("keyTuningCents", 0.0);
    r.startOffsetMs = (double) state["startOffsetMs"];

    const juce::ScopedLock sl (beatLock);
    currentBeat = r;
    bpmMultiplier = state.getProperty ("multiplier", 1.0);
    useRelativeKey = (bool) state.getProperty ("useRelativeKey", false);
    previewNeedsReload = true; // picked up on the message thread by pollFetcher()
}

// =============================================================================
juce::File KlopBeatPullerProcessor::getToolsDir() const
{
    const auto path = settings->getValue ("toolsDir");
    return path.isNotEmpty() && juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}

void KlopBeatPullerProcessor::setToolsDir (const juce::File& dir)
{
    settings->setValue ("toolsDir", dir.getFullPathName());
    settings->saveIfNeeded();
}

juce::File KlopBeatPullerProcessor::getOutputDir() const
{
    const auto path = settings->getValue ("outputDir");
    return path.isNotEmpty() && juce::File::isAbsolutePath (path) ? juce::File (path) : klop::tools::defaultOutputDir();
}

void KlopBeatPullerProcessor::setOutputDir (const juce::File& dir)
{
    settings->setValue ("outputDir", dir.getFullPathName());
    settings->saveIfNeeded();
}

bool KlopBeatPullerProcessor::getAutoTrim() const
{
    return settings->getBoolValue ("autoTrim", true);
}

void KlopBeatPullerProcessor::setAutoTrim (bool shouldTrim)
{
    settings->setValue ("autoTrim", shouldTrim);
    settings->saveIfNeeded();
}

juce::File KlopBeatPullerProcessor::findYtDlp() const  { return klop::tools::findTool ("yt-dlp.exe", getToolsDir()); }
juce::File KlopBeatPullerProcessor::findFfmpeg() const { return klop::tools::findTool ("ffmpeg.exe", getToolsDir()); }

// =============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KlopBeatPullerProcessor();
}
