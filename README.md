![VolcaMos: a snow mountain by the sea for the volca keys, a volcano for the volca bass](docs/banner.png)

# VolcaMos

**Browse your Korg volca keys and volca bass like a software synth.** Press arrow down and the next sound is on the real hardware, playing.

A volca has no memory for sounds. VolcaMos is a VST3 plugin for Windows that is that memory: it sends a whole sound over MIDI in an instant, plays you a short pattern with it, and shows what is left to turn by hand.

![Walking through the sounds of both volcas, with the tags folding out and the list of sounds sliding away](docs/browse.gif)

## What it does

- **80 sounds** to begin with, 40 for each volca, with search, favourites and tags that stay out of the way until you want them. They were designed from the parameters rather than by ear, so treat them as starting points.
- **242 more by other owners**, if you want them: one command reads patches shared on [VolcaShare](https://www.volcashare.com). Every sound names its maker. [How that works](#more-sounds)
- **Listen while you browse.** A pattern that suits the sound plays once or in a loop while the song stands still. While the song plays, you hear its own notes change colour.
- **Only the synth**, when you want it. The list of sounds slides away to the side and the knobs grow; up and down still go to the next sound. [How that works](#only-the-synth)
- **Roll** the dice for a new sound, or **Vary** the one you have. Undo takes everything back.
- **Make your own.** Start empty or from any sound, then save it with a name, a note, a pattern and tags.
- **Your own tags**, on every sound: yours, the built-in ones and the ones from other owners. [How that works](#your-own-tags)
- **Automate everything.** Each control that takes MIDI is a host parameter. The project remembers the sound and sends it again when it opens and when the song starts.
- **Scenes.** Put up to 16 sounds for each volca in your project and let a clip choose them: one sound for the verse, another for the chorus. [How that works](#scenes)
- **Honest about your hands.** A volca does not take everything over MIDI. What you must set on the synth itself is yellow; set it, press Done, and "Hands off" lists the sounds that need nothing turned. From then on, a number in a yellow circle says how many controls a sound needs set differently. Point at the sound to read which.

## The picture is the sound

Every sound draws its own landscape, and every setting has a place in it. Turn a knob and the land moves.

![Eight sounds and their pictures](docs/pictures.png)

| | volca keys | volca bass |
| --- | --- | --- |
| **Slopes** | envelope | envelope; a wide crater when the amp EG is off |
| **Snow, lava** | how far the filter is open | how far the filter is open |
| **Night or day** | dark or bright | dark or bright |
| **Red horizon** | peak | peak |
| **Height of the sun** | octave | octave |
| **Mist** | portamento | slide |
| **Colour out of line** | detune | detune |
| **LFO** | waves on the sea (pitch), wind (cutoff) | smoke that sways (pitch), puffs (amp), glows (cutoff) |
| **And** | a summit for each note of the voicing, ridges behind for echoes | a band in the rock for each VCO, cut as its wave; trees as tall as the gate |

## Install

1. Download the zip from the [latest release](https://github.com/MosrednA/VolcaMos/releases/latest) and unpack it. You need 64-bit Windows 10 or 11.
2. Copy the folder `VolcaMos.vst3` to `C:\Program Files\Common Files\VST3`.
3. Let your DAW scan for new plugins.

The plugin is not signed. If Windows holds it back, right-click the zip, choose Properties, tick Unblock, and unpack it again.

### macOS

On macOS, VolcaMos builds as a universal VST3 and Audio Unit (Apple silicon and Intel, macOS 11 or newer). You need the Xcode Command Line Tools, CMake 3.24 or newer and Ninja (`brew install cmake ninja`).

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
tools/install.sh     # to ~/Library/Audio/Plug-Ins/{VST3,Components}, signed ad hoc
tools/package.sh     # build/VolcaMos-<version>-macos.zip
```

The plugin is not notarized. A downloaded copy may need `xattr -dr com.apple.quarantine` on the bundle before a DAW loads it. Logic does not pass an Audio Unit's MIDI on to a hardware output, so on a Mac use the VST3 in Live or REAPER to drive the volca.

### Build it yourself

You need Visual Studio with C++ and CMake 3.24 or newer. JUCE and Catch2 are fetched.

```powershell
git clone https://github.com/MosrednA/VolcaMos.git
cd VolcaMos
cmake -S . -B build -A x64
cmake --build build --config Release
.\tools\install.ps1
```

The last line copies the plugin to your own VST3 folder, `%LOCALAPPDATA%\Programs\Common\VST3`. Let your DAW scan for new plugins after that. If a long path stops the build, clone into a short folder such as `C:\src`.

## Set up

VolcaMos sends MIDI out through your DAW, so the DAW must be able to pass a plugin's MIDI on to a hardware output. It was made in REAPER and also tested in Ableton Live 12.

First, on the volca, turn on **MIDI RX Short Message**.

### REAPER

1. Make a track with the hardware MIDI output to the volca, and the audio input it comes back on.
2. Put VolcaMos on that track, before the plugins that treat the sound.
3. Choose the volca at the top. A track with "keys" or "bass" in its name chooses for itself.
4. Set **Ch** to the channel of the volca if the track sends to its original channels. Otherwise the channel of the MIDI output counts. It starts at 2 for the keys and 3 for the bass.

### Ableton Live

Live passes a plugin's MIDI on through a second track, so each volca takes two MIDI tracks and an audio track. This works in Live Lite too.

1. In Settings, under Plug-Ins, turn on **Use VST3 Plug-In System Folders**. Under Tempo & MIDI, turn on **Track** for the MIDI output your volca is on.
2. Drop VolcaMos on an empty MIDI track. It needs no instrument. Choose the volca at the top. Your MIDI clips go on this track.
3. On a second MIDI track, set **MIDI From** to the first track and, in the box below it, to **VolcaMos**. Set **Monitor** to **In**.
4. Set **MIDI To** of that second track to your MIDI output and the channel of the volca. That channel counts, not the one in VolcaMos.
5. For the sound, set an audio track to the input the volca comes back on, with **Monitor** on **In**.

With only two tracks you can still browse, and play on the volca itself: put VolcaMos on the audio track of the volca, and let one MIDI track take its MIDI from there as in steps 3 and 4. Clips with notes need the third track.

Live does not look in `%LOCALAPPDATA%\Programs\Common\VST3` by itself. If you built the plugin yourself, choose that folder as the VST3 custom folder.

### In every DAW

A volca sends nothing back: a knob you turn on the synth is invisible to the plugin, and stays until the plugin sends that control again. **Send all** does so at once.

**Octave** on a volca counts for its own keys and sequencer, not for notes that come in over MIDI. So VolcaMos moves those notes itself: 8' on the keys and 3 on the bass play them as written, and each step is an octave. A note that is already down stays where it is.

| Key | |
| --- | --- |
| Up, Down | the next sound |
| Enter | hear it again |
| R, V | roll, vary |
| N, S | new sound, save |
| T | show or hide the tags |
| L | show or hide the list of sounds |
| Ctrl+Z, Ctrl+Y | undo, redo |

The **More** button has redo, a new empty sound, favourite and delete.

## Only the synth

![The window of the volca keys without the list of sounds](docs/synth.png)

Click the slim grip on the edge of the list, or press L, and the list slides away. The window stays as large, the picture gets wider and the knobs grow. The same grip, now at the left edge of the window, brings the list back.

Up and down still go through the sounds as you had filtered them. The next window opens the way you left this one.

## Scenes

The row under the picture holds 16 sounds for each volca. They are saved with your project.

- **Click an empty one** to put the present sound there. Click a filled one to choose it.
- **Right-click** to put another sound in it, or to empty it.
- **From a clip or MIDI item:** CC 102 with the number of the scene as its value, 1 to 16. In Ableton Live that is an envelope in the clip: MIDI Ctrl, then 102.
- **With automation:** the parameter **Scene**.

A whole sound takes 30 ms to send, and what differs goes first. For a clean start, put the change just before the first note. What only a hand can set does not change along, so sounds that agree on the yellow controls go best together.

## Your own tags

<img src="docs/tags.png" width="400" alt="The list of sounds with three tags of the user's own, one of them chosen">

- **Make one:** open the tags (key T) and click **+ Tag**. It is in the save window too.
- **Put it on a sound:** right-click the sound and choose **Your tags**.
- **Rename or delete it:** right-click the tag.

They have a line around them, and they filter and search like the others. They are kept in `Documents\VolcaMos\Tags.xml`, not in the sound's own file, so they do not travel along when you share a sound.

## More sounds

```powershell
python tools/found.py
```

The script is in the download too, and needs [Python](https://www.python.org). It reads 242 shared patches, 144 for the keys and 98 for the bass, from VolcaShare into `Documents\VolcaMos\Found`. Nobody states a licence for them, so this repository has only the links. In the list, right-click a sound to open its maker's page. [Sources](docs/sources.md)

Thank you to everyone who shares patches there.

## Your sounds are text

They are in `Documents\VolcaMos\Presets`, one small file each, easy to share or edit. A few lines of one:

```
volcamos 1
synth bass
name Mole
note Deep, blind and friendly.
tags Bass, Dark, Still
play Slow
octave 1
cutoffeg 8
hand cutoff 11:00
hand wave1 Saw
```

## For developers

`core/` is plain C++20 without JUCE: the controls of both synths, the preset format, the pacing of the MIDI messages, the patterns and the dice. `plugin/` is the JUCE side. `ctest --test-dir build -C Release` runs the tests. [AGENTS.md](AGENTS.md) has the full map, the CC tables and the reasons behind the behaviour.

## Licence

VolcaMos is free software under the [AGPLv3](LICENSE). The fonts Dela Gothic One and Barlow are under the SIL Open Font License, see [plugin/fonts](plugin/fonts). It is made with [JUCE](https://juce.com). VST is a trademark of Steinberg.

volca is a trademark of Korg. This project is not made, supported or approved by Korg.
