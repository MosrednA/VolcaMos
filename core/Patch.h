#pragma once

// A sound: what a preset file, the host's project and the undo history hold.
// One setting per line; whatever is left out has its starting value:
//
//   volcamos 1
//   synth keys
//   name Sunken Choir
//   tags Voice, Dark, Pad
//   play Chord
//   voice Poly
//   cutoff 48
//   hand peak 10:30

#include "Volca.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace volca
{

struct Patch
{
    explicit Patch (Synth);

    Synth synth;
    std::string name = "Init";
    std::string note;           ///< a line about what to listen for
    std::vector<std::string> tags;
    std::string play;           ///< the pattern that suits it
    std::string maker;          ///< who made it; empty for VolcaMos's own sounds and the user's
    std::string source;         ///< the web page it comes from
    std::string licence;        ///< as stated there
    std::string values;         ///< "exact", or "estimated" from a picture or a text
    std::array<int, maxControls> value {};
    std::array<int, maxHands> hand {};

    /** Without what presets leave alone, unless `everything`. */
    std::string toText (bool everything) const;
    bool hasTag (std::string_view) const;
    bool operator== (const Patch&) const = default;
};

struct ReadPatch
{
    std::optional<Patch> patch;
    std::string problem;              ///< why there is no patch
    std::vector<std::string> skipped; ///< lines this version does not know
};
ReadPatch readPatch (const std::string& text);

/** "10:30" for a hand knob, the name of the choice for a switch. */
std::string handText (const Hand&, int value);
std::string controlText (const Control&, int value);

/** The tags the browser offers, by what they are about. */
struct TagGroup { const char* name; std::vector<const char*> tags; };
const std::vector<TagGroup>& tagGroups();

const std::vector<Patch>& factoryPatches();

} // namespace volca
