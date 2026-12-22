#include "Dice.h"

#include <algorithm>
#include <cmath>

namespace volca
{

namespace
{
/** Where a knob may land. */
struct Range { int low, high; };

struct KeysRecipe
{
    std::vector<const char*> tags;
    const char* play;
    std::vector<int> voices, octaves;
    Range detune, cutoff, vcfEg, lfoRate, lfoPitch, lfoCutoff, attack, decay, sustain, delayTime, delayFeedback, portamento, vcoEg;
};

struct BassRecipe
{
    std::vector<const char*> tags;
    const char* play;
    std::vector<int> octaves;
    Range slide, lfoRate, lfoInt, attack, decay, cutoffEg, spread; ///< spread in steps of 2 cents
    int interval; ///< how likely oscillator 3 goes an octave down, in percent
};

// Nothing high and open: no 2' and 1', and no bright filter over a ring.
const std::vector<KeysRecipe>& keysRecipes()
{
    using namespace keys;
    static const std::vector<KeysRecipe> list {
        { { "Pad", "Dark", "Slow" }, "Two chords", { poly }, { 1, 2 }, { 8, 36 }, { 28, 62 }, { 5, 45 }, { 5, 35 }, { 0, 3 }, { 4, 30 }, { 45, 90 }, { 70, 100 }, { 70, 120 }, { 50, 110 }, { 0, 60 }, { 0, 20 }, { 0, 0 } },
        { { "Pluck", "Echo" }, "Arpeggio", { poly, octaves, fifth }, { 2, 3 }, { 4, 26 }, { 20, 60 }, { 35, 80 }, { 10, 60 }, { 0, 2 }, { 0, 14 }, { 0, 4 }, { 34, 62 }, { 0, 20 }, { 40, 100 }, { 25, 80 }, { 0, 10 }, { 0, 0 } },
        { { "Bass", "Warm" }, "Low line", { unison, octaves, fifth }, { 0, 1 }, { 6, 34 }, { 18, 58 }, { 15, 75 }, { 5, 60 }, { 0, 2 }, { 0, 24 }, { 0, 6 }, { 40, 75 }, { 20, 100 }, { 20, 60 }, { 0, 15 }, { 0, 40 }, { 0, 0 } },
        { { "Drone", "Strange", "Slow" }, "Long note", { fifth, unisonRing, unison }, { 0, 1, 2 }, { 20, 90 }, { 24, 60 }, { 0, 30 }, { 2, 30 }, { 0, 12 }, { 20, 70 }, { 50, 100 }, { 70, 110 }, { 90, 127 }, { 60, 127 }, { 30, 85 }, { 30, 90 }, { 0, 10 } },
        { { "Stab", "Dirty" }, "Stabs", { poly, unison }, { 1, 2 }, { 15, 45 }, { 25, 65 }, { 30, 75 }, { 10, 60 }, { 0, 2 }, { 0, 10 }, { 0, 3 }, { 32, 56 }, { 0, 40 }, { 30, 90 }, { 10, 65 }, { 0, 5 }, { 0, 6 } },
        { { "Metallic", "Pluck", "Strange" }, "Few notes", { polyRing, unisonRing }, { 1, 2 }, { 10, 80 }, { 20, 62 }, { 10, 50 }, { 5, 50 }, { 0, 6 }, { 0, 20 }, { 0, 8 }, { 45, 80 }, { 0, 40 }, { 50, 120 }, { 25, 80 }, { 0, 20 }, { 0, 12 } },
        { { "Effect", "Wobble", "Strange" }, "Long note", { poly, unison, fifth, unisonRing }, { 0, 1, 2 }, { 10, 70 }, { 20, 65 }, { 0, 50 }, { 45, 95 }, { 4, 50 }, { 20, 80 }, { 0, 60 }, { 60, 110 }, { 60, 127 }, { 20, 127 }, { 30, 90 }, { 0, 80 }, { 0, 60 } },
        { { "Lead", "Soft", "Gliding" }, "Line", { unison, octaves, fifth }, { 1, 2 }, { 6, 30 }, { 34, 68 }, { 5, 40 }, { 58, 72 }, { 1, 5 }, { 0, 10 }, { 8, 40 }, { 45, 80 }, { 70, 115 }, { 50, 100 }, { 15, 60 }, { 20, 60 }, { 0, 0 } },
    };
    return list;
}

const std::vector<BassRecipe>& bassRecipes()
{
    static const std::vector<BassRecipe> list {
        { { "Bass", "Warm", "Still" }, "Line", { 1, 2 }, { 10, 45 }, { 20, 60 }, { 0, 4 }, { 0, 3 }, { 45, 80 }, { 10, 50 }, { 0, 6 }, 0 },
        { { "Pluck", "Hollow" }, "Octaves", { 2, 3 }, { 0, 30 }, { 20, 60 }, { 0, 4 }, { 0, 2 }, { 22, 48 }, { 50, 110 }, { 0, 8 }, 25 },
        { { "Bass", "Wobble" }, "Slow", { 1, 2 }, { 20, 70 }, { 45, 90 }, { 45, 110 }, { 0, 12 }, { 70, 110 }, { 0, 40 }, { 3, 12 }, 15 },
        { { "Drone", "Dark", "Slow" }, "Long note", { 1, 2 }, { 40, 100 }, { 3, 30 }, { 15, 60 }, { 40, 90 }, { 80, 120 }, { 5, 50 }, { 5, 18 }, 35 },
        { { "Bass", "Dirty" }, "Sixteenths", { 1, 2 }, { 10, 50 }, { 20, 80 }, { 0, 12 }, { 0, 2 }, { 25, 58 }, { 55, 120 }, { 3, 16 }, 20 },
        { { "Strange", "Stab" }, "Hits", { 1, 2, 3 }, { 0, 60 }, { 30, 110 }, { 10, 90 }, { 0, 6 }, { 20, 60 }, { 30, 110 }, { 8, 40 }, 60 },
    };
    return list;
}

int pick (Range r, std::mt19937& random) { return std::uniform_int_distribution<int> (r.low, r.high) (random); }
bool chance (int percent, std::mt19937& random) { return pick ({ 1, 100 }, random) <= percent; }
template <typename List>
const auto& pickFrom (const List& list, std::mt19937& random) { return list[static_cast<size_t> (pick ({ 0, static_cast<int> (list.size()) - 1 }, random))]; }

std::string madeUpName (std::mt19937& random)
{
    static const std::vector<const char*> first { "Ash", "Basalt", "Blind", "Broken", "Buried", "Cold", "Copper", "Distant", "Drowned", "Dusty", "Hollow", "Iron", "Late",
                                                  "Lost", "Low", "Mossy", "Night", "Paper", "Quiet", "Rusted", "Salt", "Second", "Sleeping", "Slow", "Smoke", "Velvet" };
    static const std::vector<const char*> second { "Animal", "Bridge", "Cellar", "Choir", "Crater", "Engine", "Ferry", "Fossil", "Garden", "Ghost", "Harbour", "Lantern",
                                                   "Machine", "Moth", "Mouth", "Orchard", "Procession", "River", "Signal", "Staircase", "Stone", "Temple", "Tide", "Tunnel", "Weather", "Whale" };
    return std::string (pickFrom (first, random)) + " " + pickFrom (second, random);
}

void rollKeys (Patch& p, std::mt19937& random)
{
    using namespace keys;
    const auto& r = pickFrom (keysRecipes(), random);
    p.tags.assign (r.tags.begin(), r.tags.end());
    p.play = r.play;
    const auto set = [&] (int control, Range range) { p.value[static_cast<size_t> (control)] = pick (range, random); };
    p.value[voice] = pickFrom (r.voices, random);
    p.value[octave] = pickFrom (r.octaves, random);
    set (portamento, r.portamento);
    set (detune, r.detune);
    set (vcoEg, r.vcoEg);
    set (cutoff, r.cutoff);
    set (vcfEg, r.vcfEg);
    set (lfoRate, r.lfoRate);
    set (lfoPitch, r.lfoPitch);
    set (lfoCutoff, r.lfoCutoff);
    set (attack, r.attack);
    set (decay, r.decay);
    set (sustain, r.sustain);
    set (delayTime, r.delayTime);
    set (delayFeedback, r.delayFeedback);
}

void rollBass (Patch& p, std::mt19937& random)
{
    using namespace bass;
    const bool lfoGoesSomewhere = p.hand[lfoAmp] + p.hand[lfoPitch] + p.hand[lfoCutoff] > 0;
    const BassRecipe* r = nullptr;
    do
        r = &pickFrom (bassRecipes(), random);
    while (! lfoGoesSomewhere && r->lfoInt.low > 0);
    p.tags.assign (r->tags.begin(), r->tags.end());
    p.play = r->play;
    p.value[octave] = pickFrom (r->octaves, random);
    p.value[slide] = pick (r->slide, random);
    p.value[lfoRate] = pick (r->lfoRate, random);
    // A pitch LFO is meant to be small.
    p.value[lfoInt] = pick (r->lfoInt, random) / (p.hand[lfoPitch] == 1 ? 5 : 1);
    p.value[attack] = pick (r->attack, random);
    p.value[decay] = pick (r->decay, random);
    p.value[cutoffEg] = pick (r->cutoffEg, random);
    // Oscillator 1 keeps the note; the others lean to either side of it.
    p.value[pitch1] = inTune;
    p.value[pitch2] = tuneHigh + pick (r->spread, random);
    p.value[pitch3] = tuneLow - pick (r->spread, random);
    if (chance (r->interval, random))
        p.value[pitch3] = 0; // the end of the knob: an octave down
}
} // namespace

Patch roll (Synth synth, const std::array<int, maxHands>& hands, std::mt19937& random)
{
    Patch p (synth);
    p.hand = hands;
    p.name = madeUpName (random);
    synth == Synth::keys ? rollKeys (p, random) : rollBass (p, random);
    return p;
}

Patch vary (const Patch& from, std::mt19937& random)
{
    Patch p = from;
    const auto& controls = info (p.synth).controls;
    std::vector<size_t> knobs;
    const auto isPitch = [&] (size_t c) { return p.synth == Synth::bass && c >= bass::pitch1 && c <= bass::pitch3; };
    for (size_t c = 0; c < controls.size(); ++c)
        if (controls[c].choices.empty() && controls[c].inPreset && ! (isPitch (c) && std::abs (bass::semitones (p.value[c])) >= 0.8)) // an interval stays one
            knobs.push_back (c);
    std::shuffle (knobs.begin(), knobs.end(), random);
    std::normal_distribution<double> step (0.0, 11.0);
    size_t moved = 0;
    for (const auto c : knobs)
    {
        // Pitch moves a hair at most; an LFO on pitch or a self-feeding echo gets out of hand quickly.
        const double size = isPitch (c) ? 0.5 : p.synth == Synth::keys && (c == keys::lfoPitch || c == keys::vcoEg) ? 0.25 : 1.0;
        const int top = p.synth == Synth::keys && c == keys::delayFeedback ? std::max (p.value[c], 95) : 127;
        const int low = isPitch (c) ? 18 : 0;
        const int now = std::clamp (p.value[c] + static_cast<int> (std::lround (step (random) * size)), low, isPitch (c) ? 109 : top);
        moved += now != p.value[c] ? 1 : 0;
        p.value[c] = now;
        if (moved == 6)
            break;
    }
    if (p == from) // every step rounded to nothing
        p.value[knobs.front()] += p.value[knobs.front()] < 64 ? 1 : -1;
    if (! p.name.ends_with (" *"))
        p.name += " *";
    return p;
}

} // namespace volca
