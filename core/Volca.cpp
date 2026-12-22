#include "Volca.h"

#include <cmath>

namespace volca
{

int Control::toCC (int value) const
{
    if (choices.empty())
        return value;
    const auto& c = choices[static_cast<size_t> (value)];
    return (c.low + c.high) / 2;
}

namespace
{
template <typename List>
int indexOf (const List& list, std::string_view id)
{
    for (size_t i = 0; i < list.size(); ++i)
        if (id == list[i].id)
            return static_cast<int> (i);
    return -1;
}

const Info keysInfo {
    "keys", "volca keys", 2, 3,
    {
        { 5, "portamento", "VCO", "Portamento", "How long a note takes to glide to the next one.", 0, {} },
        { 11, "expression", "Level", "Expression", "How loud the synth plays. Presets leave it alone.", 127, {}, false },
        { 40, "voice", "VCO", "Voice", "Poly plays chords of three notes. The others put all three oscillators on one note.", 0,
          { { "Poly", 0, 12 }, { "Unison", 13, 37 }, { "Octave", 38, 62 }, { "Fifth", 63, 87 }, { "Unison Ring", 88, 112 }, { "Poly Ring", 113, 127 } } },
        { 41, "octave", "VCO", "Octave", "8' plays your notes as written, each step moves the next ones an octave. The volca does that for its own keys only, so the plugin does it here.", 2,
          { { "32'", 0, 21 }, { "16'", 22, 43 }, { "8'", 44, 65 }, { "4'", 66, 87 }, { "2'", 88, 109 }, { "1'", 110, 127 } } },
        { 42, "detune", "VCO", "Detune", "Spreads the three oscillators apart.", 16, {} },
        { 43, "vcoeg", "VCO", "EG Int", "How far the envelope bends the pitch.", 0, {} },
        { 44, "cutoff", "VCF", "Cutoff", "How bright the sound is before the envelope and the LFO move it.", 72, {} },
        { 45, "vcfeg", "VCF", "EG Int", "How far the envelope opens the filter.", 30, {} },
        { 46, "lforate", "LFO", "Rate", "The speed of the LFO.", 40, {} },
        { 47, "lfopitch", "LFO", "Pitch Int", "How much the LFO moves the pitch.", 0, {} },
        { 48, "lfocutoff", "LFO", "Cutoff Int", "How much the LFO moves the filter.", 0, {} },
        { 49, "attack", "EG", "Attack", "How long a note takes to rise.", 4, {} },
        { 50, "decay", "EG", "Decay/Rel", "How long a note falls, and rings on after the key is let go.", 60, {} },
        { 51, "sustain", "EG", "Sustain", "The level a held note stays at.", 90, {} },
        { 52, "delaytime", "Delay", "Time", "The time between two echoes.", 60, {} },
        { 53, "delayfeedback", "Delay", "Feedback", "How many echoes there are. Near the end it feeds itself.", 0, {} },
    },
    {
        { "peak", "Peak", "Peak", "Turn PEAK, under VCF.", 5, {} },
        { "lfowave", "LFO wave", "LFO wave", "Hold FUNC and press SAW, TRI or SQR.", 1, { "Saw", "Triangle", "Square" } },
        { "triggersync", "LFO trigger sync", "LFO sync", "Hold FUNC and press TRIGGER SYNC: light on starts the LFO again at every note.", 0, { "Off", "On" } },
        { "tempodelay", "Tempo delay", "Tempo delay", "Hold FUNC and press TEMPO DELAY: light on ties the echoes to the tempo.", 0, { "Off", "On" } },
    }
};

const Info bassInfo {
    "bass", "volca bass", 3, 1,
    {
        { 5, "slide", "Notes", "Slide Time", "How long a slide from one note to the next takes.", 30, {} },
        { 11, "expression", "Level", "Expression", "How loud the synth plays. Presets leave it alone.", 127, {}, false },
        { 40, "octave", "VCO", "Octave", "3 plays your notes as written, each step moves the next ones an octave. The volca does that for its own keys only, so the plugin does it here.", 2,
          { { "1", 0, 21 }, { "2", 22, 43 }, { "3", 44, 65 }, { "4", 66, 87 }, { "5", 88, 109 }, { "6", 110, 127 } } },
        { 41, "lforate", "LFO", "Rate", "The speed of the LFO.", 50, {} },
        { 42, "lfoint", "LFO", "Int", "How much the LFO moves what its three switches point at.", 0, {} },
        { 43, "pitch1", "Pitch", "VCO 1", "Detunes oscillator 1, up to an octave each way. Double-click for the middle.", bass::inTune, {} },
        { 44, "pitch2", "Pitch", "VCO 2", "Detunes oscillator 2, up to an octave each way. Double-click for the middle.", bass::inTune, {} },
        { 45, "pitch3", "Pitch", "VCO 3", "Detunes oscillator 3, up to an octave each way. Double-click for the middle.", bass::inTune, {} },
        { 46, "attack", "EG", "Attack", "How long a note takes to rise.", 0, {} },
        { 47, "decay", "EG", "Decay/Rel", "How long a note falls, and rings on after the key is let go.", 60, {} },
        { 48, "cutoffeg", "EG", "EG Int", "How far the envelope opens the filter.", 50, {} },
        { 49, "gate", "Notes", "Gate Time", "How long the synth's own sequencer holds a step.", 90, {} },
    },
    {
        { "cutoff", "Cutoff", "Cutoff", "Turn the big CUTOFF knob.", 8, {} },
        { "peak", "Peak", "Peak", "Turn PEAK.", 6, {} },
        { "wave1", "VCO 1 wave", "VCO 1", "Hold FUNC and press step 8: light off is saw, on is square. To mute it, hold FUNC and press VCO1.", 0, { "Saw", "Square", "Mute" } },
        { "wave2", "VCO 2 wave", "VCO 2", "Hold FUNC and press step 9: light off is saw, on is square. To mute it, hold FUNC and press VCO2.", 0, { "Saw", "Square", "Mute" } },
        { "wave3", "VCO 3 wave", "VCO 3", "Hold FUNC and press step 10: light off is saw, on is square. To mute it, hold FUNC and press VCO3.", 0, { "Saw", "Square", "Mute" } },
        { "lfowave", "LFO wave", "LFO", "Hold FUNC and press step 7: light off is triangle, on is square.", 0, { "Triangle", "Square" } },
        { "lfoamp", "LFO to amp", "to Amp", "Hold FUNC and press step 4.", 0, { "Off", "On" } },
        { "lfopitch", "LFO to pitch", "to Pitch", "Hold FUNC and press step 5.", 0, { "Off", "On" } },
        { "lfocutoff", "LFO to cutoff", "to Cutoff", "Hold FUNC and press step 6.", 1, { "Off", "On" } },
        { "sustain", "Sustain", "Sustain", "Hold FUNC and press step 11.", 1, { "Off", "On" } },
        { "ampeg", "Amp EG", "Amp EG", "Hold FUNC and press step 12.", 1, { "Off", "On" } },
    }
};
} // namespace

int Info::findControl (std::string_view wanted) const { return indexOf (controls, wanted); }
int Info::findHand (std::string_view wanted) const { return indexOf (hands, wanted); }

double bass::semitones (int value)
{
    if (value < tuneLow)
        return -semitones (127 - value);
    if (value <= tuneHigh)
        return 0.0;
    if (value <= 110)
        return 0.02 * (value - tuneHigh);
    if (value <= 115)
        return 0.8 + 0.04 * (value - 110);
    return value == 127 ? 12.0 : value - 114.0;
}

std::string bass::tuningText (int value)
{
    const double away = semitones (value);
    if (away == 0.0)
        return "In tune";
    const bool cents = std::abs (away) < 0.99;
    return (away > 0.0 ? "+" : "-") + std::to_string (std::lround (std::abs (away) * (cents ? 100.0 : 1.0))) + (cents ? " ct" : " st");
}

const Info& info (Synth s) { return s == Synth::keys ? keysInfo : bassInfo; }

} // namespace volca
