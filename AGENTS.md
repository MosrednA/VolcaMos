# VolcaMos

VST3 plugin (Windows x64 and macOS universal, there also as Audio Unit; JUCE, C++20) that controls a Korg volca keys and a volca bass from REAPER over MIDI CC, and lets you browse presets and hear
each one on the real synth at once. By MosrednA. Interface text is English. What belongs to the maker's own computer and studio is in `AGENTS.local.md`, which is not in git; read it when it is there.

Status: 2026-12-27, version 0.3.0. The macOS build came from Dowager Code (pull request 2) and is a beta: tests and auval pass, and Dowager Code drove a volca keys with the 0.2.0 zip from Live 12; nobody here has tried that on a Mac. The route is proven: both volcas follow the plugin, from REAPER and from Ableton Live. Moving notes with Octave is tested without the hardware. **The 80 own
sounds were designed from the parameters**, not by ear; expect corrections. 242 patches by other people come from VolcaShare with exact values.

## Where things are

| Path | What |
| --- | --- |
| `core/` | Plain C++, no JUCE. `Volca` (the controls and hand controls of both synths), `Patch` (preset text), `Sender` (paces the CCs), `NoteShift` (Octave for MIDI notes), `Audition` (the patterns), `Dice`. |
| `presets/*.volcamos` | Factory sounds, embedded in file name order: that order is the order in the browser. Grouped by hand position, so a long walk with arrow down needs nothing turned. |
| `tools/found.py`, `tools/found.txt` | Patches other people share: links, tags and a pattern in git, the patches themselves only in `Documents/VolcaMos/Found`, because nobody states a licence. `docs/sources.md` says what was searched. |
| `plugin/Processor`, `plugin/Library` | The JUCE side. The library (own, found and user sounds, favourites, the user's tags, hand positions, window size) is shared by all instances in a process and lives in `Documents/VolcaMos`. |
| `plugin/Platform.h` | The words and keys that differ between Windows and macOS (Recycle Bin or Trash, Ctrl or Cmd). |
| `plugin/ui/` | `Panel` (window), `Browser`, `Controls`, `Print` (the picture of a sound), `Theme`. |
| `plugin/tools/snapshot.cpp` | Pictures of the window without a host. |
| `tools/reaper_route.py` | The host test: renders a song and one with scenes in a REAPER of its own and reads the MIDI behind the plugin. |
| `tools/readme_gif.py` | Makes the moving picture at the top of the README. |
| `tools/package.ps1`, `tools/package.sh` | Make the zip for a GitHub release from the Release build, one on Windows and one on a Mac, each with its own READ ME. A release has both, from the same commit. |
| `tools/install.ps1` | Installs, also while a DAW has the plugin loaded, and compares the files. |
| `tools/install.sh` | The same on a Mac, for the VST3 and the Audio Unit; signs them ad hoc, which Apple silicon needs. |

## Build, check, install

```powershell
cmake -S . -B build -A x64 -DPLUGINVAL_EXECUTABLE=C:/path/to/pluginval.exe
cmake --build build --config Release -- -m:6 -v:m
ctest --test-dir build -C Release -j 4 --output-on-failure
python tools/reaper_route.py
python tools/found.py
build\plugin\Release\VolcaMos_snapshot.exe renders\x.png --synth bass --preset "Sick Whale"
tools\install.ps1
```

On a Mac, with the Xcode Command Line Tools, CMake and Ninja:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
tools/install.sh
auval -strict -v aumf Vmos MsrA   # in the desktop session; over SSH it does not see the user's own Components folder
tools/package.sh
```

Without `PLUGINVAL_EXECUTABLE` that one test is left out. `reaper_route.py` needs `mostools`, which is not public. With `VOLCAMOS_FOUND` set to the Found folder, the core tests read all of it too. Run `install.ps1` in the visible terminal; an agent shell can have a redirected AppData.

## How it behaves, and why

- Choosing a sound, undo, opening the project, play start and "Send all" send **every** control, because a knob turned by hand is invisible. Turning a knob or automation sends only what changed.
- One CC every 2 ms (half the cable), never within 1 ms of a note in the same block. A whole sound takes 30 ms; the audition waits for it.
- A CC from the track (a MIDI item) is passed on and not answered. It wins until the plugin's own knob moves.
- Expression is the level: presets, dice and undo of a preset choice leave it alone.
- The audition runs only while the host stands still, and stops for the song, for the user's own keys, for another synth or channel, for bypass and when the window closes. Closing the window waits up to
  0.1 s for the audio thread to send the note-offs. It can only sound with the window open, so removing the plugin passes through the same way.
- The dice change only what goes over MIDI and build on how the synth stands now. Recipes in `core/Dice.cpp` keep high registers and open filters out: no shrill leads.
- **Scenes**: 16 sounds for each volca, kept in the project and not in the library, so a number always means the same sound. Chosen by CC 102 with value 1 to 16 on any channel, by the parameter `scene`, or by a click.
  The switch is made on the audio thread at the place of the CC: a note right behind it has the new octave, and of the 16 CCs those that differ go first. The CC itself is not passed on; one for an empty scene is.
  The scene that plays already is not sent again, because a clip that goes round says it every time; so a knob turned by hand stays. Another sound from the browser makes the scene "None". Expression stays, as with presets.
  CC 102 since 2026-12-24, before that 20: on the volca drum, which may come, 20 is EG Attack 1 (split channels) or EG Release of part 1 (single channel). 102 is in none of Korg's charts for the keys, bass and drum.
  CC 20 is passed on like any other; nobody depended on it yet (user).
- A hand control is yellow as long as the plugin does not know that the synth stands that way; "Done" tells it. "Hands off" in the browser shows the sounds that need nothing turned.
  The number in a yellow circle is how many controls a sound needs set differently; pointing at the sound names them. Until the first "Done" there are no numbers: they were the same (11) on every sound and the user asked what they were.
- The user makes, edits, renames and deletes only their own sounds. A name that belongs to an own or found sound is refused, so a name always means one sound. After Delete the sound stays loaded and can
  be saved again. Every old file goes to the Recycle Bin (on a Mac the Trash).
- The user's own tags go on every sound, also on those of the plugin and found ones, which they cannot edit. So they are kept by name of the sound in `Tags.xml` and not in the sound's file:
  a rename or delete is one change, and no project or undo step brings an old name back. Not in `Settings.xml`, because an older version in another DAW writes that without them.
  They are made with "+ Tag" (tags open, or the save sheet) or by a right click on a sound, and have a line around them. Right-click one to rename or delete it. Delete asks when sounds have it: there is no Recycle Bin for it.
  The built-in tags stay as they are, and a tag of the user cannot have the name of one or of a filter.
- One window, the user's choice of 2026-12-23 after "hide some of the features" on Reddit. The tags are folded away behind a button (key T) and small when open; the chosen ones stay in sight, so a short list always says why.
  Whether they are open is kept in the settings and read when a window opens. Next to the picture are Roll, Vary, Undo, Save and More; Redo, New, favourite and Delete are in More.
  Delete there does not ask, because the Recycle Bin has it.
  Built and rejected: separate views Browse, Tweak and Both, with Browse as the same list and a large picture ("hetzelfde als both") and as a gallery of pictures ("ongeveer net zoveel in beeld, alleen groter").
  The slim grip half-way down the edge of the list (key L) slides the list of sounds away, as a sidebar on a website; the window stays as large and the synth takes the room, with a wider picture and larger knobs
  that have their value beside the name. Asked for by the user on 2026-12-24, who turned down a "Hide list" button at the top with a window that got narrower. Up and down still go on through the sounds
  as they were filtered; T brings the list back with its tags open. Kept in the settings like the tags. The first time the list is open and the tags are folded (user, 2026-12-24).
  The user chose the grip from four drawn ones; not chosen: a small tab beside Tags (the first), a round button, a line over the whole height with a bare arrow, a button in the row of the search field.
  Sketched and not chosen: every name on one screen in columns by kind, a map from dark to bright, a small window.
- Zoom (Dowager Code, pull request 3): Ctrl or Cmd with +, - and 0, and More > Zoom, in steps from 60 to 200 %, the range of dragging the corner. The keys also work with the save sheet open. The size is kept when the window closes.
- The picture is different for each synth and shows every setting (a test holds that), without jumps while a knob turns: no random numbers from a hash. The pictures must tell sounds apart;
  `--prints 48x34` of the snapshot tool draws them all on one sheet. Median distance to the most similar one went from 4.8 to 12.1 (keys) and 2.2 to 10.2 (bass), of 255.
  Rejected: thin strands of snow or lava, and even stripes under a flat rim ("slierten").
- A found sound names its maker in the list and keeps it when it is varied or saved. The user cannot delete it from the plugin; `found.py` writes the folder anew.
- A new instance takes the volca from the track name ("bass" or "keys") until the user chooses.

## Rules that cost something to learn

- **Permanent**: plugin code `Vmos`, manufacturer `MsrA`, bundle id `com.mosredna.volcamos`, the parameter ids (`keys.cutoff`), their order and the order of the choices. Append, never insert.
- A test REAPER with a new settings folder adds the user's own VST3 folder to its path and then tests the *installed* plugin. `reaper_route.py` prevents that and stops when it happens anyway.
- The C++ runtime is linked in (`CMAKE_MSVC_RUNTIME_LIBRARY`). Without that the plugin needs MSVCP140.dll and does not load on a clean Windows. `package.ps1` refuses such a build.
- Ableton Live 12.4 (Lite) was tested by hand on 2026-12-23 with both volcas: the effect goes on an empty MIDI track, a second track takes its MIDI ("MIDI From", then "VolcaMos") and sends it out.
  Notes and CCs both arrive: one held note, recorded from the keys, changed with every sound, and went from -67 dB with Cutoff at 0 to -40 dB at 127. Live's MIDI To channel replaces the
  plugin's. Its VST3 system folders leave out `%LOCALAPPDATA%\Programs\Common\VST3`, and it hides the plugin window when another track is selected.
  A saved set opens with its sound and sends it when the song starts. Automation and scenes were tested by recording the second track and reading the saved set: a clip with CC 20 (the scene CC up to 0.1.5), automation of Scene and of Cutoff.
- Two tracks in Live do not carry clips. With the plugin on the volca's audio track and one MIDI track that takes its MIDI, browsing and the audition work, but on that MIDI track a clip is silent with Monitor In,
  and with Auto it plays while the plugin's CCs no longer arrive. A sidechain offers no hardware inputs. External Instrument could save a track, but Lite does not have it: untested.
- **The Octave CC does not move notes that come in over MIDI**, on both volcas (measured 2026-12-23: C#4 stays 277 Hz on the keys at 32', 16', 8' and 4'; A3 stays 220 Hz on the bass at 1 to 6). It does count for the
  volca's own keys and sequencer. So the plugin moves the notes itself (`core/NoteShift.h`): the song, the user's keys and the audition alike, and it still sends the CC. 8' and 3 are as written, chosen by the
  user; there is no switch for it. A note ends at the pitch it began, also after a change of octave or in bypass.
- Over MIDI both volcas sound as written. The keys go from A0 (21) to A6 (93), measured with an A in each octave; beyond that they fold back by octaves. The bass went down to A-1 (9) and up to at least A6.
- **Why scenes go by CC or parameter and not by program change** (measured in REAPER 2026-12-23 with a probe plugin). A program change never reaches `processBlock`: JUCE turns it into `setCurrentProgram`, and only with more than one
  program. In REAPER that came 0.7 s late, the first of two was lost, and in an offline render nothing came. Live sends program changes to VST3 since 12.2, but one way for both hosts is simpler.
- **What the host caused may not go back to it as an edit** (Live 12.4, 2026-12-23). When a scene from a clip reported its knobs, Live recorded them over the automation of the set. Versions up to 0.1.2 also reported them when a set
  opened, and "Re-Enable Automation" lit up. So scenes and `setStateInformation` use `setQuietly`; only what the user does in the window is reported.
- On macOS the plugin is signed ad hoc and not notarized: a downloaded copy loads only after `xattr -dr com.apple.quarantine`. Logic does not pass an Audio Unit's MIDI on to a hardware output (Dowager Code), so the README points to the VST3.
- A `<VST` block without its base64 header does not load the plugin, and MIDI then passes as if all were well.

## Open, to be found out on the hardware

- Whether the bass's pitch knobs follow the table below on a real synth, by ear.
- Whether overlapping MIDI notes slide on the bass, and whether Gate Time does anything for MIDI notes. The patterns play one note at a time.
- Whether the CCs sent while a project opens arrive before REAPER has its MIDI outputs open. Play start sends them again.

## Hardware and routing

- In REAPER the plugin sits on the synth's own track, before the plugins that treat its sound. The track has the MIDI item, the hardware MIDI output (with the channel) and the armed, monitored
  audio input. The plugin outputs MIDI to the track and passes audio through; it does not open the MIDI port itself.
- Both volcas transmit nothing: turning a knob on the hardware is invisible to the plugin. The last CC or the last hand movement wins.
- CC and notes are only taken with "MIDI RX Short Message" on.
- No program change, no SysEx, no patch dump.
- volca keys: 3 voices. volca bass: one note at a time.

## CC, from Korg's text files (revision 0.01, 2013-06-23)

Source: https://www.korg.com/us/support/download/manual/0/138/2739/ (keys) and https://www.korg.com/us/support/download/manual/0/140/2737/ (bass).
The bass chart also exists as a PDF of 2015 that was not read.

| CC | volca keys | volca bass |
| --- | --- | --- |
| 5 | Portamento | Slide Time |
| 11 | Expression | Expression |
| 40 | Voice: 0-12 Poly, 13-37 Unison, 38-62 Octave, 63-87 Fifth, 88-112 Unison Ring, 113-127 Poly Ring | Octave: 0-21, 22-43, 44-65, 66-87, 88-109, 110-127 = 1 to 6 |
| 41 | Octave: 0-21 32', 22-43 16', 44-65 8', 66-87 4', 88-109 2', 110-127 1' | LFO Rate |
| 42 | Detune | LFO Int |
| 43 | VCO EG Int | VCO Pitch 1 |
| 44 | Cutoff | VCO Pitch 2 |
| 45 | VCF EG Int | VCO Pitch 3 |
| 46 | LFO Rate | EG Attack |
| 47 | LFO Pitch Int | EG Decay/Release |
| 48 | LFO Cutoff Int | Cutoff EG Int |
| 49 | EG Attack | Gate Time |
| 50 | EG Decay/Release | |
| 51 | EG Sustain | |
| 52 | Delay Time | |
| 53 | Delay Feedback | |

Only by hand (owner's manuals): on both Peak and the LFO wave (keys: saw, triangle, square; bass: triangle, square); on the bass also Cutoff, the wave of each VCO (saw, square), what the LFO
moves (amp, pitch, cutoff), muting a VCO, Sustain on/off and Amp EG on/off; on the keys also LFO trigger sync and tempo delay. A preset stores where they belong and shows it; it never pretends to set them. Left out of the plugin: the bass's VCO groups (assumed one
group).
VCO Pitch on the bass detunes it: presets that leave the unison must be meant that way, and there is one click back to in tune.
**57 to 70 is all in tune**; from there 2 cents a step up to 110 (80 cents), then to a semitone at 115 and whole semitones to an octave at 126, and the same downwards (127 minus the value). From
VolcaShare's source, not measured here (`bass::semitones`). Detuning by a few steps from 64 does nothing: the first version of 35 own bass sounds had that mistake.
