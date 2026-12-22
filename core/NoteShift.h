#pragma once

#include "Volca.h"

#include <array>
#include <utility>

namespace volca
{

/** How far the Octave of a synth moves a note, in semitones. The synths take
    that control over MIDI but use it for their own keys and sequencer only. */
inline int octaveShift (Synth s, int choice)
{
    const auto& i = info (s);
    return 12 * (choice - i.controls[static_cast<size_t> (s == Synth::keys ? static_cast<int> (keys::octave) : static_cast<int> (bass::octave))].initial);
}

/** Moves notes, and ends each one at the pitch it began at, also when the
    octave has changed in between. Channels are 0 to 15. */
class NoteShift
{
public:
    NoteShift() { for (auto& channel : sounding) channel.fill (-1); }

    /** The pitch to begin. Calls end (pitch) for the same key still down at another one. */
    template <typename End>
    int begin (int channel, int key, int semitones, End&& end)
    {
        auto& now = at (channel, key);
        const int pitch = moved (key, semitones);
        if (now >= 0 && now != pitch)
            end (static_cast<int> (now));
        now = static_cast<signed char> (pitch);
        return pitch;
    }

    int finish (int channel, int key, int semitones)
    {
        const int was = std::exchange (at (channel, key), static_cast<signed char> (-1));
        return was >= 0 ? was : moved (key, semitones);
    }

    /** Where a key that is down sounds, for its pressure. */
    int find (int channel, int key, int semitones)
    {
        const int now = at (channel, key);
        return now >= 0 ? now : moved (key, semitones);
    }

private:
    static int moved (int key, int semitones)
    {
        int pitch = key + semitones;
        while (pitch < 0)
            pitch += 12;
        while (pitch > 127)
            pitch -= 12;
        return pitch;
    }
    signed char& at (int channel, int key) { return sounding[static_cast<size_t> (channel)][static_cast<size_t> (key)]; }

    std::array<std::array<signed char, 128>, 16> sounding;
};

} // namespace volca
