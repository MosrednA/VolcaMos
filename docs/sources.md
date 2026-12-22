# Sources of patches

Searched on 2026-12-22 for patches for the volca keys and the volca bass.

## Used: VolcaShare

https://www.volcashare.com, a library where owners share patches. Every knob is kept as a MIDI value, also the ones without a CC (Peak, the bass's Cutoff) and the switches, so nothing had to be
estimated from a picture. On that day it listed 272 patches for the keys and 173 for the bass. [`tools/found.txt`](../tools/found.txt) links the 144 and 98 that are used; the rest were tests, doubles,
hardly changed starting points, or shrill.

- **Licence**: the site's code is GPL-3.0 (https://github.com/waterjump/volca-share); for the patches neither the site nor the makers state one. So only links and our own tags are in this repository.
  `python tools/found.py` reads the pages into `Documents/VolcaMos/Found`, on the computer where they are used.
- **Kept with each sound**: maker, page, licence ("none stated") and how the values were read ("exact"). A maker who shared without an account is "anonymous".
- **Rounded**: only what is set by hand, to the nearest half hour on the clock.
- **Left out**: the bass's VCO groups (41 patches use three separate parts, 24 use two; as a MIDI instrument it is taken as one part), Step Trigger, tempo, and sequences. A switch that does nothing
  in a sound (the LFO's wave while the LFO is at 0, tempo delay without feedback) stays in its usual position, so there is less to turn.

Its code also holds a table of what the bass's pitch knobs do (`emulator_constants.es6`), which matches the intervals that makers write in their notes. See AGENTS.md.

## Looked at and not used

| Source | Why not |
| --- | --- |
| [Tinctures of Technology, wah on the volca keys](https://tinturesoftech.blogspot.com/2019/05/designing-sound-using-example-from-song_11.html) | A good lesson, but the last knobs are "turn until you like it". |
| [ChrisLody, 80s brass lead](https://www.matrixsynth.com/2019/01/korg-volca-keys-80s-style-synth-brass.html) | The patch sheet is a Dropbox download behind the video; not fetched. A brass lead. |
| [My Volca Keys patches, Korg Forums](http://www.korgforums.com/forum/phpBB3/viewtopic.php?p=708330) | The site did not answer. Worth another try. |
| [Pad and string machine, macProVideo](https://macprovideo.com/article/audio-hardware/transform-korg-volca-keys-into-a-pad-string-machine) | Refuses automated reading. |
| Reddit r/volcas | Refuses automated reading. |
| [Volca Keys Patches by pietrowsky, Freesound](https://freesound.org/people/pietrowsky/packs/31255/) | Recordings, no settings. The same maker is on VolcaShare. |
| [Synthmata](https://synthmata.github.io/volca-keys/), [wavesontable](https://wavesontable.com/korg-volca-keys-patch/), [Volca.CC](https://github.com/JHAvrick/volcacc), [LNX_Studio](https://github.com/neilcosgrove/LNX_Studio) | Editors without a bank of sounds. |
| [J74 Volca Control](https://www.synthtopia.com/content/2013/12/01/j74-volca-control-software-editors-control-surfaces-for-the-korg-volca-series/), Tony Horgan's Expert Guides on Scribd | Paid. |
