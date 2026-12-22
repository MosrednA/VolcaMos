#pragma once

// What the two synths have: the controls they take over MIDI, and the ones only
// a hand can set. From Korg's MIDI implementation files and owner's manuals.

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace volca
{

enum class Synth { keys, bass };
inline constexpr int numSynths = 2;
/** Controls of one synth, at most. */
inline constexpr int maxControls = 16;
inline constexpr int maxHands = 12;

/** A position of a selector, and the CC values that mean it. */
struct Choice { const char* name; int low, high; };

/** A control the synth takes over MIDI. Its value is the CC value, or for a
    selector the index of the choice. */
struct Control
{
    int cc;
    const char* id;    ///< permanent: hosts and presets store it
    const char* section; ///< the part of the panel it is in
    const char* name;
    const char* help;
    int initial;         ///< for Octave also the one that leaves notes as written
    std::vector<Choice> choices; ///< empty for a knob
    bool inPreset = true;

    int last() const { return choices.empty() ? 127 : static_cast<int> (choices.size()) - 1; }
    int toCC (int value) const;
};

/** Something only a hand can set. A knob's value is in half hours on the clock,
    from 0 (7 o'clock) to 20 (5 o'clock); a switch's is the index of the choice. */
struct Hand
{
    const char* id;
    const char* name;
    const char* label;   ///< short, for on the panel
    const char* how;     ///< which knob to turn or buttons to press
    int initial;
    std::vector<const char*> choices; ///< empty for a knob

    static constexpr int lastOnClock = 20;
    int last() const { return choices.empty() ? lastOnClock : static_cast<int> (choices.size()) - 1; }
};

struct Info
{
    const char* id;
    const char* name;
    int channel;         ///< to start with, 1 to 16
    int voices;
    std::vector<Control> controls;
    std::vector<Hand> hands;

    int findControl (std::string_view id) const;
    int findHand (std::string_view id) const;
};

const Info& info (Synth);

namespace keys
{
enum { portamento, expression, voice, octave, detune, vcoEg, cutoff, vcfEg, lfoRate, lfoPitch, lfoCutoff, attack, decay, sustain, delayTime, delayFeedback, count };
enum { peak, lfoWave, triggerSync, tempoDelay, handCount };
enum Voice { poly, unison, octaves, fifth, unisonRing, polyRing };
}

namespace bass
{
enum { slide, expression, octave, lfoRate, lfoInt, pitch1, pitch2, pitch3, attack, decay, cutoffEg, gate, count };
enum { cutoff, peak, wave1, wave2, wave3, lfoWave, lfoAmp, lfoPitch, lfoCutoff, sustain, ampEg, handCount };
enum Wave { saw, square, mute };
/** The middle of a pitch knob. Around it nothing happens: from `tuneLow` to
    `tuneHigh` the oscillator is in tune. */
inline constexpr int inTune = 64, tuneLow = 57, tuneHigh = 70;
/** How far a pitch knob takes its oscillator from the note, in semitones:
    steps of 2 cents outside the middle, whole semitones near the ends. As
    VolcaShare's author read them off the synth's display. */
double semitones (int value);
/** "In tune", "+12 ct" or "-7 st". */
std::string tuningText (int value);
}

} // namespace volca
