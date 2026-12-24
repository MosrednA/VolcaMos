"""Proves in a real REAPER what leaves the plugin's slot on a track.

Renders a small project in an instance of its own (own settings folder, invisible desktop, no audio device), so an
open REAPER is not touched. Track: MIDI item > VolcaMos > a JSFX that writes every MIDI message into the audio.
What the JSFX reads is what a hardware MIDI output of that track gets.

    python tools/reaper_route.py [folder with VolcaMos.vst3]
"""
from __future__ import annotations

import base64
import os
import shutil
import struct
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import soundfile as sf

sys.path.insert(0, "C:/Projects/MosWaveMusic")
from mostools.render import REAPER_EXE, HiddenProcess  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
NUMBER = 30604543  # the number REAPER gives this plugin
GUID = "ABCDEF019182FAEB4D737241566D6F73"
PROBE = """desc:MIDI probe
@init
ext_noinit = 1;
@slider
@block
n = 0;
while (midirecv(o, a, b, c)) ( q[n*3] = max(o, n ? q[n*3-3] + 1 : 0); q[n*3+1] = a / 256; q[n*3+2] = (b * 128 + c) / 16384; n += 1; );
i = 0; at = 0;
@sample
spl0 = 0; spl1 = 0;
at < n && q[at*3] <= i ? ( spl0 = q[at*3+1]; spl1 = q[at*3+2]; at += 1; );
i += 1;
"""


def chunk(state: bytes) -> str:
    """A VST3 with two inputs and two outputs, as REAPER stores it."""
    body = struct.pack("<II", len(state), 1) + state + bytes(8)
    head = struct.pack("<II", NUMBER, 0xFEED5EEE) + struct.pack("<IQQ", 2, 1, 2) + struct.pack("<IQQ", 2, 1, 2) + struct.pack("<III", len(body), 1, 0xFFFF)
    parts = [head] + [body[i:i + 96] for i in range(0, len(body), 96)] + [bytes.fromhex("000010000000")]
    return "\n".join("        " + base64.b64encode(part).decode() for part in parts)


def state() -> bytes:
    """A project in which the volca keys has Sustain at 33 and Octave at 16', as the plugin saves it."""
    text = '<?xml version="1.0" encoding="UTF-8"?> <VolcaMos synth="keys" chosen="1" listen="1"><keys channel="2">volcamos 1&#10;synth keys&#10;octave 16&#39;&#10;sustain 33&#10;</keys></VolcaMos>'.encode()
    return struct.pack("<II", 0x21324356, len(text)) + text + b"\0"


def scenes() -> bytes:
    """Three scenes in the volca keys: Octave at 32', 8' and 4', and Cutoff at 11, 22 and 33."""
    sound = "volcamos 1&#10;synth keys&#10;octave {}&#39;&#10;cutoff {}&#10;"
    kept = "".join(f'<scene synth="keys" number="{n}">{sound.format(octave, n * 11)}</scene>' for n, octave in ((1, 32), (2, 8), (3, 4)))
    text = f'<?xml version="1.0" encoding="UTF-8"?> <VolcaMos synth="keys" chosen="1" listen="1" scene="1"><keys channel="2">{sound.format(32, 11)}</keys>{kept}</VolcaMos>'.encode()
    return struct.pack("<II", 0x21324356, len(text)) + text + b"\0"


# 960 ticks a beat at 120: two notes and two controllers, all on channel 2.
SONG = ["E 480 91 3c 63", "E 0 b1 01 21", "E 480 81 3c 00", "E 0 b1 2c 0c", "E 960 91 40 50", "E 480 81 40 00", "E 480 b1 7b 00"]
CUTOFF = (6, 1.5, 0.787402)
# CC 102 (hex 66) chooses scene 2 at 0.5 s, on another channel, with a note right behind it; the parameter Scene goes to 3 at 1.25 s.
SCENES = ["E 480 91 3c 63", "E 240 81 3c 00", "E 240 b0 66 02", "E 10 91 3c 63", "E 470 81 3c 00", "E 0 b0 66 02", "E 1200 91 3c 63", "E 240 81 3c 00", "E 480 b1 7b 00"]
SCENE = (28, 1.25, 0.1875)


def project(out: Path, midi: list[str], automation: tuple[int, float, float], plugin_state: bytes) -> str:
    index, when, value = automation
    start = 0.25 if automation is CUTOFF else 0.0625
    return f"""<REAPER_PROJECT 0.1 "7.0/win64" 0
  TEMPO 120 4 4
  SAMPLERATE 48000 1 0
  RENDER_FILE "{out.parent}"
  RENDER_PATTERN "{out.stem}"
  RENDER_FMT 0 2 48000
  RENDER_1X 0
  RENDER_RANGE 0 0 2 0 1000
  RENDER_STEMS 0
  <RENDER_CFG
    ZXZhdyAAAQ==
  >
  <TRACK
    NAME Volca
    VOLPAN 1 0 -1 -1 1
    <FXCHAIN
      SHOW 0
      BYPASS 0 0 0
      <VST "VST3: VolcaMos (MosrednA)" VolcaMos.vst3 0 "" {NUMBER}{{{GUID}}} ""
{chunk(plugin_state)}
      >
      <PARMENV {index} 0 1 0.5
        ACT 1 -1
        VIS 0 1 1
        ARM 0
        DEFSHAPE 1 -1 -1
        PT 0 {start} 1
        PT {when} {value} 1
      >
      WAK 0 0
      BYPASS 0 0 0
      <JS probe ""
        - - - -
      >
      WAK 0 0
    >
    <ITEM
      POSITION 0
      LENGTH 2
      LOOP 0
      <SOURCE MIDI
        HASDATA 1 960 QN
        {chr(10).join("        " + m for m in midi).strip()}
      >
    >
  >
>
"""


def run(config: Path, rpp: Path, seconds: float = 60) -> None:
    process = HiddenProcess([str(REAPER_EXE), "-newinst", "-nosplash", "-ignoreerrors", "-cfgfile", str(config / "reaper.ini"), "-renderproject", str(rpp)])
    end = time.time() + seconds
    while process.poll() is None:
        if time.time() > end:
            process.kill()
            raise SystemExit("REAPER did not finish.")
        time.sleep(0.2)


def main() -> int:
    source = Path(sys.argv[1]) if len(sys.argv) > 1 and sys.argv[1] != '--keep' else ROOT / "build/plugin/VolcaMos_artefacts/Release/VST3"
    work = Path(tempfile.mkdtemp(prefix="volcamos-route-"))
    config = work / "cfg"
    (config / "Effects").mkdir(parents=True)
    (config / "Effects/probe").write_text(PROBE)
    shutil.copytree(source / "VolcaMos.vst3", work / "vst/VolcaMos.vst3")
    # The user's list of scanned plugins, so that only VolcaMos is scanned.
    cache = (Path(os.environ["APPDATA"]) / "REAPER/reaper-vstplugins64.ini").read_text(errors="replace")
    (config / "reaper-vstplugins64.ini").write_text("\n".join(line for line in cache.splitlines() if "VolcaMos" not in line) + "\n")
    # A new REAPER adds the user's own VST3 folder to the path and would take the installed plugin. These two make
    # it one that has run before.
    shutil.copy(Path(os.environ["APPDATA"]) / "REAPER/reaper-install-rev.txt", config)
    (config / "reaper.ini").write_text(f"[REAPER]\nvstpath64={work / 'vst'}\nvstfullstate=49989\nerrnowarn=65535\nverchk=0\n[audioconfig]\nmode=4\n")
    began = time.time()
    HiddenProcess(["cmd.exe", "/c", "exit"])  # makes the invisible desktop before two threads want it
    shutil.copytree(config, work / "cfg2")
    jobs = [("song", config, project(work / "song.wav", SONG, CUTOFF, state())), ("scenes", work / "cfg2", project(work / "scenes.wav", SCENES, SCENE, scenes()))]
    with ThreadPoolExecutor(2) as pool:
        events, played = pool.map(lambda job: render(work, *job), jobs)
    print(f"rendered in {time.time() - began:.1f} s")
    ccs = [e for e in events if e[1] == 0xB1]
    checks = song_checks(events, ccs) | scene_checks(played)
    for what, good in checks.items():
        print("ok   " if good else "FAIL ", what)
    if '--keep' in sys.argv:
        print(work)
    else:
        shutil.rmtree(work, ignore_errors=True)
    return 0 if all(checks.values()) else 1


Event = tuple[float, int, int, int]


def render(work: Path, name: str, config: Path, text: str) -> list[Event]:
    rpp = work / f"{name}.rpp"
    rpp.write_text(text)
    run(config, rpp)
    if "Programs" in (config / "reaper.ini").read_text(errors="replace"):
        raise SystemExit("REAPER put the installed plugins back in its path, so this says nothing about the build.")
    audio, rate = sf.read(work / f"{name}.wav")
    events = []
    for i in range(len(audio)):
        if audio[i, 0] > 0:
            data = round(audio[i, 1] * 16384)
            events.append((i / rate, round(audio[i, 0] * 256), data >> 7, data & 127))
    print(name + "\n" + "\n".join(f"  {t:8.4f} s  {status:02x} {a:3d} {b:3d}" for t, status, a, b in events))
    return events


def song_checks(events: list[Event], ccs: list[Event]) -> dict[str, bool]:
    return {
        "two notes in, two notes out": sum(1 for e in events if e[1] == 0x91) == 2 and sum(1 for e in events if e[1] == 0x81) == 2,
        "Octave at 16' plays them an octave lower": [e[2] for e in events if e[1] in (0x91, 0x81)] == [48, 48, 52, 52],
        "nothing on another channel": all(e[1] & 15 == 1 for e in events),
        "all 16 controls go out when the song starts": len({e[2] for e in ccs if e[0] < 0.1}) == 16,
        "the project's own sound comes back": (51, 33) in {e[2:] for e in ccs if e[0] < 0.1},
        "automation of Cutoff arrives": any(e[2:] == (44, 100) and 1.45 < e[0] < 1.55 for e in ccs),
        "the plugin does not answer a CC from the MIDI item": sum(1 for e in ccs if e[2] == 44) == 3,
        "a CC from the MIDI item passes": any(e[2:] == (1, 33) for e in ccs),
    }


def scene_checks(events: list[Event]) -> dict[str, bool]:
    ccs = [e for e in events if e[1] == 0xB1]
    cutoff = [(round(e[0], 2), e[3]) for e in ccs if e[2] == 44]
    return {
        "a CC in the MIDI item chooses a scene": any(v == 22 and 0.5 <= t < 0.52 for t, v in cutoff),
        "the note right behind it has the scene's octave": [e[2] for e in events if e[1] == 0x91] == [36, 60, 72],
        "automation chooses a scene": any(v == 33 and 1.24 <= t < 1.27 for t, v in cutoff),
        "each scene goes out whole, and once": [sum(1 for e in ccs if a <= e[0] < b) for a, b in ((0, 0.45), (0.45, 1.2), (1.2, 2))] == [16, 16, 16],
        "the CC that chooses stays behind": all(e[2] != 102 for e in events if e[1] & 0xF0 == 0xB0),
    }


if __name__ == "__main__":
    raise SystemExit(main())
