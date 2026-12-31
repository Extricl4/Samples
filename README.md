# Obsidian Samples

Find, hear and drag in your samples. A VST3 instrument for your music program and a standalone app, for Windows.

**Download:** open the [`windows-build`](../../tree/windows-build) branch and get `ObsidianSamples-Windows.zip`. It holds the plugin, the app, `install.bat` and a short read-me.

## What it does

- Reads your sample folders where they are and sorts every sound by what it is: drums, bass, melodies, guitars, vocals, pads, effects, MIDI. Nothing is moved, renamed or changed.
- Finds tempo and key from the names, checks the tempo against the real length of the loop, and corrects names that are wrong.
- Keeps loops together with their stems, dry and wet versions, MIDI and Serum presets.
- Plays WAV, AIFF, FLAC, OGG, MP3 and MIDI. *Match my tempo* follows your project without changing the pitch.
- Back and forward on the side buttons of the mouse.
- Updates itself: it looks for a new version now and then, and a button shows up when there is one.
- Favourites, your own folders, search, filters, and dragging straight into your project.

## How it is built

| File | What is in it |
| --- | --- |
| `Source/Sort.js` | Works out what each sound is, from its name and folders |
| `Source/Library` | Finds and reads the files, remembers the result, draws the waveforms |
| `Source/Player` | Playback, tempo matching, the MIDI instruments |
| `Source/Prefs` | Favourites, folders and settings |
| `Source/Browse` | What the list shows |
| `Source/Updater` | Finds, checks and installs new versions |
| `Source/MainView`, `Source/Look` | The window |
| `Source/Plugin`, `Source/Standalone` | The VST3 and the app |
| `tests` | Engine tests, and a robot that clicks through the window |

GitHub builds and tests every change on Windows (`.github/workflows/build.yml`). A build that passes every test goes to `windows-build`, with the text in `whats-new.txt`, and is what the app offers as an update; one that fails goes to `windows-failed`. To build it yourself: `cmake -S . -B build -A x64`, then `cmake --build build --config Release`.

Uses [JUCE](https://juce.com), [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) (MIT) and the [Figtree](https://github.com/erikdkennedy/figtree) font (OFL).
