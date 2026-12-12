![Klop Beat Puller — YouTube to FL Studio beat puller with BPM, key & bar-1 trim](assets/banner.png)

# Klop Beat Puller

VST3 instrument for FL Studio. Paste a YouTube link → it downloads the audio,
detects the BPM and musical key/scale, and gives you an MP3 / WAV tile you drag
onto Playlist Track 1.

```
URL ─► yt-dlp (best audio → WAV) ─► BPM + key detector ─► ffmpeg (WAV → MP3 320k)
     ─► <Music>\Klop Beat Puller\<title> [140 BPM - F#m].mp3 / .wav ─► drag into FL
```

A VST3 plugin cannot place clips on the playlist or change the project tempo
(the plugin API doesn't allow it), so those two steps are a drag and a paste:
**drag the tile onto Track 1**, then **Copy BPM** and paste into FL's tempo box.

## Requirements

| What | Install |
|---|---|
| Visual Studio 2026 Build Tools, C++ workload (MSVC) | `winget install Microsoft.VisualStudio.BuildTools --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"` |
| CMake ≥ 3.22 | already on PATH |
| yt-dlp (runtime) | `winget install yt-dlp.yt-dlp` |
| ffmpeg (runtime) | `winget install Gyan.FFmpeg` |
| Deno (recommended, runtime) | `winget install DenoLand.Deno` — yt-dlp needs a JS runtime for YouTube; without it some formats are missing and future YouTube changes may break downloads |

JUCE 8.0.15 is fetched by CMake on first configure. MinGW is **not** supported by JUCE 8.

## Build

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target KlopBeatPuller_VST3 BpmTests BpmCli
.\build\BpmTests_artefacts\Release\BpmTests.exe
```

Install the plugin (admin shell), then rescan plugins in FL Studio:

```powershell
Copy-Item -Recurse -Force ".\build\KlopBeatPuller_artefacts\Release\VST3\Klop Beat Puller.vst3" "C:\Program Files\Common Files\VST3\"
```

A Standalone exe is also built (`KlopBeatPuller_Standalone`) for testing outside FL.

## Using it in FL Studio

1. Channel Rack → **+** → *Klop Beat Puller* (it is a generator, so the Play preview sounds through its channel).
2. Paste the link (**Paste** button or Ctrl+V) → **Pull**.
3. When done: drag **MP3** or **WAV** onto Playlist Track 1. WAV is sample-accurate; MP3 has a few ms of encoder padding at the start.
4. **Copy** → click FL's tempo display → paste. If the tempo looks half/double, use **1/2x** / **2x**.
5. Use the detected key (e.g. **F# MIN**) for FL's Piano Roll scale highlighting or pitch correction; use **Rel ...** to flip to the relative major/minor when ambiguous.
6. **To Auto-Tune** sends the 7 scale notes via MIDI Out to Antares Auto-Tune Pro / Artist (or FL Pitcher / Waves Tune).

### Send to Auto-Tune (one-time FL Studio MIDI routing)

Antares Auto-Key's native link is closed/proprietary, so Klop Beat Puller uses standard
VST3 MIDI Output to feed Auto-Tune's **Learn Scale from MIDI**:

1. In Klop Beat Puller's FL Wrapper (**Gear → Plug**), set **MIDI Output Port** (e.g. `5`).
2. In Auto-Tune Pro / Artist's FL Wrapper (**Gear → Plug**), set **MIDI Input Port** to the same port (`5`).
3. In Auto-Tune, click **Learn Scale from MIDI**, then click **To Auto-Tune** in Klop Beat Puller — all 7 notes of the detected major/minor scale are transmitted cleanly over MIDI.

The last pulled beat is saved with the FL project.

### Where tools are looked for

`yt-dlp.exe` / `ffmpeg.exe` are searched in: the folder chosen with **Tools...**, next to the
plugin, `%APPDATA%\KlopBeatPuller\bin`, the winget Links folder, then `PATH`.
yt-dlp 2023.11 or newer is required (`--color never`). If downloads start failing, run
`yt-dlp -U` (or `winget upgrade yt-dlp.yt-dlp`) — YouTube changes break old versions.

## Auto-trim (starts on the beat)

Downloaded beats usually have 20–400 ms of silence or encoder gap before the first
hit, which puts the clip off the grid when dropped at bar 1. With **Auto-trim** on
(default), `Source/BeatAligner.cpp`:

1. finds the first audible sample (-40 dB below peak, sample accurate);
2. finds the beat grid from a 1 ms energy-rise curve folded at the detected tempo over the
   **whole track** (tempo refined ±0.2 %), so the drums set the grid even when the intro is
   ambient / beatless;
3. if the first sound is on the grid (±25 ms) the file starts exactly there; if only an
   inaudible fade-in (< -36 dB vs the loudest moment) comes before the beat, that is cut and
   the file starts on the beat; an audible pickup keeps the grid beat before it (padding
   silence if that lands before 0).

Check what it would do to files on disk:

```powershell
.\build\BpmCli_artefacts\Release\BpmCli.exe --align "C:\path\beat.wav"
```

The WAV is written sample-exact; the MP3 is encoded from it. MP3 encoders add ~25 ms of
priming that some decoders don't remove, so **use the WAV tile when timing matters**.
Synthetic tests: lead-ins of 25 ms – 1.234 s land within 0.01 ms; pickups within 2 ms; inaudible fade-ins are cut to the beat.

## Look

Dark obsidian & crimson terminal UI (pure `#000000` background, `#0a0a0a` hairline
cards, `#e1263d` crimson phosphor accents, monospace `$` terminal buttons with animated fill
sweep, segmented red pixel progress bar, and an animated 14×10 pixel slime mascot in the idle
state; see `Source/PixelArt.cpp` and `Source/PixelLookAndFeel.cpp`). Render it without a DAW:

```powershell
.\build\UiSnapshot_artefacts\Release\UiSnapshot.exe .\snapshots
```

Regenerate the GitHub README banner (`assets/banner.png`) and Social Preview (`assets/social-preview.png`) from the live editor:

```powershell
cmake --build build --config Release --target BannerGen
.\build\BannerGen_artefacts\Release\BannerGen.exe .\assets
```

## Key & scale detection

`Source/KeyDetector.cpp` — detects all 24 major and minor keys tuned for modern beats:

1. anti-aliased windowed-sinc downsample to ~11 kHz and 8192-point Hann STFT (~1.35 Hz/bin);
2. local-prominence spectral peak picking with parabolic sub-bin interpolation to reject
   broadband drum noise (snares, hats, claps);
3. global A4 tuning-deviation estimation (handles pitched/detuned samples cleanly);
4. dual-band tuned chromagram (harmonic mid-band + 808/bass root band) matched against
   modern pop/beat major and minor profiles so natural-minor beats don't flip to relative major.

Detected keys are tagged in output filenames (`<title> [140 BPM - F#m].wav`), shown next to
BPM with a **Rel** toggle for the relative major/minor, and printed by `BpmCli`.

## BPM detection

`Source/BpmDetector.cpp` — spectral-flux onset envelope at ~172 fps, autocorrelation,
a 4-tooth comb with a log-tempo prior (centred 130 BPM, 0.8 octaves wide) to choose
the octave, then a 16-tooth comb over ±1 BPM for sub-0.1 BPM precision. Values within
0.12 of an integer are snapped. Range 60–200 BPM.

Synthetic test results (`BpmTests`): boom bap 88/92/95.5, lo-fi 72, house 124/128,
trap 130/140/150 and drill 142 all exact (±0.02). Four-on-the-floor at 174 reads as 87
— half/double time is inherently ambiguous there, which is what **1/2x / 2x** are for.

Check it against real files:

```powershell
.\build\BpmCli_artefacts\Release\BpmCli.exe "C:\path\beat1.wav" "C:\path\beat2.mp3"
```

Run the plugin's whole fetch job without FL (same code path as the Pull button):

```powershell
.\build\BpmCli_artefacts\Release\BpmCli.exe --pull "https://www.youtube.com/watch?v=..." ".\test-out"
```

## Layout

| File | Role |
|---|---|
| `Source/BpmDetector.*` | tempo estimation |
| `Source/KeyDetector.*` | musical key & scale estimation (24 major / minor keys) |
| `Source/BeatFetcher.*` | background job: yt-dlp → BPM & key → trim → ffmpeg → move to output folder |
| `Source/BeatAligner.*` | finds where the beat grid starts (auto-trim) |
| `Source/PixelArt.*`, `Source/PixelLookAndFeel.*` | dark crimson terminal theme, animated `$` buttons, pixel mascot |
| `Tools/UiSnapshot.cpp` | renders the editor to PNG |
| `Tools/GenerateBanners.cpp` | generates the GitHub README banner (`2560×840`) and Social Preview (`1280×640`) |
| `Source/ToolLocator.*` | finds yt-dlp / ffmpeg, app-data and output folders |
| `Source/PluginProcessor.*` | preview playback, host tempo, saved state, settings |
| `Source/PluginEditor.*` | UI, drag tiles, BPM & key readouts |
| `Tests/BpmTests.cpp` | synthetic tempo, alignment, and key detection tests |
| `Tools/BpmCli.cpp` | BPM & key analysis of files on disk |

## Legal

Downloading from YouTube is against YouTube's Terms of Service, and most beats are
copyrighted. Use this for material you own or have permission to use, and don't
release music built on downloaded beats without a licence from the producer.

## License

Licensed under the [GNU Affero General Public License v3.0](LICENSE) (AGPL-3.0),
matching JUCE 8's open-source license.
