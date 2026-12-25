"""Reads the patches of tools/found.txt from VolcaShare into Documents/VolcaMos/Found, where the plugin lists them.

    python tools/found.py [folder]

VolcaShare keeps every knob as a MIDI value, so what goes over MIDI is exact. A knob without a CC becomes a position
on the clock, to the nearest half hour. Nobody states a licence for the patches: they stay out of this repository.
Pages are read once and kept in build/found.
"""

import ctypes
import hashlib
import html
import re
import sys
import time
import uuid
from dataclasses import dataclass
from pathlib import Path
from urllib.parse import parse_qsl
from urllib.request import Request, urlopen

SITE = "https://www.volcashare.com"
HERE = Path(__file__).resolve().parent
CACHE = HERE.parent / "build" / "found"

VOICES = ((12, "Poly"), (37, "Unison"), (62, "Octave"), (87, "Fifth"), (112, "Unison Ring"), (127, "Poly Ring"))
REGISTERS = {"keys": ("32'", "16'", "8'", "4'", "2'", "1'"), "bass": ("1", "2", "3", "4", "5", "6")}
KNOBS = {
    "keys": {"portamento": "portamento", "detune": "detune", "vcoeg": "vco_eg_int", "cutoff": "cutoff", "vcfeg": "vcf_eg_int",
             "lforate": "lfo_rate", "lfopitch": "lfo_pitch_int", "lfocutoff": "lfo_cutoff_int", "attack": "attack",
             "decay": "decay_release", "sustain": "sustain", "delaytime": "delay_time", "delayfeedback": "delay_feedback"},
    "bass": {"slide": "slide_time", "lforate": "lfo_rate", "lfoint": "lfo_int", "pitch1": "vco1_pitch", "pitch2": "vco2_pitch",
             "pitch3": "vco3_pitch", "attack": "attack", "decay": "decay_release", "cutoffeg": "cutoff_eg_int", "gate": "gate_time"},
}


@dataclass(frozen=True)
class Wanted:
    synth: str
    page: str
    tags: str
    play: str
    name: str


@dataclass(frozen=True)
class Page:
    name: str
    maker: str
    note: str
    knobs: dict[str, int]
    switches: dict[str, str]


@dataclass(frozen=True)
class Found:
    wanted: Wanted
    page: Page
    hands: dict[str, str]


def wanted_list() -> list[Wanted]:
    result = []
    for line in (HERE / "found.txt").read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#"):
            synth, page, tags, play, *name = (part.strip() for part in line.split("|"))
            result.append(Wanted(synth, page, tags, play, name[0] if name else ""))
    return result


def read(page: str) -> str:
    kept = CACHE / (hashlib.sha1(page.encode()).hexdigest()[:16] + ".html")
    if not kept.exists():
        with urlopen(Request(SITE + page, headers={"User-Agent": "Mozilla/5.0"}), timeout=30) as answer:
            text = answer.read().decode("utf-8", "replace")
        CACHE.mkdir(parents=True, exist_ok=True)
        kept.write_text(text, encoding="utf-8")
        time.sleep(0.5)
    return kept.read_text(encoding="utf-8")


def plain(fragment: str) -> str:
    """One line of text: a line break in it would become a setting of its own."""
    text = html.unescape(re.sub(r"<[^>]+>", " ", fragment))
    return " ".join("".join(c if c.isprintable() else " " for c in text).split())


def first(pattern: str, text: str) -> str:
    match = re.search(pattern, text, re.S)
    return match[1] if match else ""


def shorten(note: str, most: int = 110) -> str:
    if len(note) <= most:
        return note
    sentence = re.match(r".{20,%d}?[.!?](?= )" % most, note)
    return sentence[0] if sentence else note[: most - 1].rsplit(" ", 1)[0] + "…"


def parse(text: str) -> Page:
    title = plain(first(r"<title>(.*?)</title>", text)).removesuffix(" | VolcaShare")
    name, _, maker = title.rpartition(" by ")
    knobs = {knob: int(float(value)) for value, knob in re.findall(r"data-midi='([\d.]+)' id='(\w+)'", text)}
    switches = dict(parse_qsl(html.unescape(first(r'href="/(?:keys|bass)/emulator\?([^"]+)"', text))))
    switches["tempo_delay"] = "true" if first(r"class='light (\w+)' id='tempo_delay_light'", text) == "lit" else "false"
    if any(not 0 <= value <= 127 for value in knobs.values()):
        raise ValueError(f"{title}: a value outside MIDI")
    note = plain(first(r'<label for="patch_notes">.*?<div class=\'well\'>(.*?)</div>', text))
    return Page(name, maker if re.search(r"\w{2}", maker) else "anonymous", shorten(note), knobs, switches)


def clock(value: int) -> str:
    half_hours = round(value / 127 * 20)
    hour = 7 + half_hours // 2
    return f"{hour - 12 if hour > 12 else hour}:{'30' if half_hours % 2 else '00'}"


def on(value: bool) -> str:
    return "On" if value else "Off"


def hands(synth: str, page: Page) -> dict[str, str]:
    """What has no CC. A switch that does nothing in this sound stays as it usually is, so there is less to set."""
    k, s = page.knobs, page.switches
    if synth == "keys":
        lfo = k["lfo_pitch_int"] + k["lfo_cutoff_int"] > 0
        return {"peak": clock(k["peak"]), "lfowave": s["lfo_shape"].title() if lfo else "Triangle",
                "triggersync": on(lfo and s["lfo_trigger_sync"] == "true"), "tempodelay": on(k["delay_feedback"] > 0 and s["tempo_delay"] == "true")}
    lfo = k["lfo_int"] > 0
    waves = {f"wave{n}": "Mute" if s[f"vco{n}_active"] != "true" else "Square" if s[f"vco{n}_wave"] == "square" else "Saw" for n in (1, 2, 3)}
    return {"cutoff": clock(k["cutoff"]), "peak": clock(k["peak"]), **waves, "lfowave": s["lfo_wave"].title() if lfo else "Triangle",
            "lfoamp": on(lfo and s["lfo_target_amp"] == "true"), "lfopitch": on(lfo and s["lfo_target_pitch"] == "true"),
            "lfocutoff": on(not lfo or s["lfo_target_cutoff"] == "true"), "sustain": on(s["sustain_on"] == "true"), "ampeg": on(s["amp_eg_on"] == "true")}


def in_turning_order(sounds: list[Found]) -> list[Found]:
    """Each sound is followed by the one that needs the fewest things turned by hand."""
    left, result = list(sounds), []
    now: dict[str, str] = {}
    while left:
        nearest = min(left, key=lambda f: (sum(f.hands[h] != now.get(h) for h in f.hands), f.page.name.lower()))
        left.remove(nearest)
        result.append(nearest)
        now = nearest.hands
    return result


def preset(found: Found, name: str) -> str:
    synth, page = found.wanted.synth, found.page
    lines = ["volcamos 1", f"synth {synth}", f"name {name}"]
    if page.note:
        lines.append(f"note {page.note}")
    lines += [f"tags {found.wanted.tags}", f"play {found.wanted.play}", f"maker {page.maker}", f"source {SITE}{found.wanted.page}", "licence none stated", "values exact"]
    if synth == "keys":
        lines.append("voice " + next(voice for top, voice in VOICES if page.knobs["voice"] <= top))
    lines.append("octave " + REGISTERS[synth][min(page.knobs["octave"] // 22, 5)])
    lines += [f"{ours} {page.knobs[theirs]}" for ours, theirs in KNOBS[synth].items()]
    lines += [f"hand {hand} {position}" for hand, position in found.hands.items()]
    return "\n".join(lines) + "\n"


def documents() -> Path:
    """Where the plugin looks: Documents can be somewhere else than in the user's folder."""
    if sys.platform != "win32":  # macOS and Linux: JUCE's userDocumentsDirectory is ~/Documents
        return Path.home() / "Documents"
    from ctypes import wintypes

    folder = (ctypes.c_byte * 16).from_buffer_copy(uuid.UUID("FDD39AD0-238F-46AF-ADB4-6C85480369C7").bytes_le)
    path = wintypes.LPWSTR()
    if ctypes.windll.shell32.SHGetKnownFolderPath(ctypes.byref(folder), 0, None, ctypes.byref(path)) != 0:
        raise OSError("Windows does not say where Documents is")
    result = Path(path.value or "")
    ctypes.windll.ole32.CoTaskMemFree(path)
    return result


def main() -> None:
    target = Path(sys.argv[1]) if len(sys.argv) > 1 else documents() / "VolcaMos" / "Found"
    sounds: dict[str, list[Found]] = {"keys": [], "bass": []}
    for wanted in wanted_list():
        page = parse(read(wanted.page))
        sounds[wanted.synth].append(Found(wanted, page, hands(wanted.synth, page)))
    for synth, list_ in sounds.items():
        folder = target / synth
        folder.mkdir(parents=True, exist_ok=True)
        for old in folder.glob("[0-9][0-9][0-9] *.volcamos"):
            old.unlink()
        names: set[str] = set()
        for number, found in enumerate(in_turning_order(list_), 1):
            name = found.wanted.name or found.page.name
            if name.lower() in names:
                name = f"{name} ({found.page.maker})"
            if name.lower() in names:
                raise ValueError(f"Two sounds are called {name}")
            names.add(name.lower())
            safe = re.sub(r"[^\w -]", "", name)[:40].strip()
            file = folder / f"{number:03} {safe}.volcamos"
            file.write_bytes(preset(found, name).encode("utf-8"))  # bytes: the line ends stay \n on Windows
        print(f"{synth}: {len(list_)} sounds by {len({f.page.maker for f in list_})} makers in {folder}")


if __name__ == "__main__":
    main()
