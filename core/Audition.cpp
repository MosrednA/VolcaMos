#include "Audition.h"

#include <algorithm>

namespace volca
{

Pattern::Pattern (const char* n, Synth s, double b, std::vector<Note> notes) : name (n), synth (s), beats (b)
{
    for (const auto& note : notes)
    {
        events.push_back ({ note.beat, note.pitch, true });
        events.push_back ({ note.beat + note.length, note.pitch, false });
    }
    std::stable_sort (events.begin(), events.end(), [] (const Event& x, const Event& y) { return x.beat != y.beat ? x.beat < y.beat : ! x.on && y.on; });
}

const std::vector<Pattern>& patterns()
{
    using enum Synth;
    // A minor throughout, so that sounds can be compared. As they are at 8' and
    // at 3; the Octave of the sound moves them. The keys have no note below A0,
    // which is two octaves under the lowest one here.
    static const std::vector<Pattern> list {
        { "Chord", keys, 6, { { 0, 4, 57 }, { 0, 4, 60 }, { 0, 4, 64 } } },
        { "Two chords", keys, 8, { { 0, 3.4, 57 }, { 0, 3.4, 60 }, { 0, 3.4, 67 }, { 3.5, 3.2, 53 }, { 3.5, 3.2, 60 }, { 3.5, 3.2, 64 } } },
        { "Stabs", keys, 5, { { 0, 0.3, 57 }, { 0, 0.3, 60 }, { 0, 0.3, 64 }, { 0.75, 0.3, 57 }, { 0.75, 0.3, 60 }, { 0.75, 0.3, 64 },
                              { 2.5, 0.3, 55 }, { 2.5, 0.3, 59 }, { 2.5, 0.3, 62 } } },
        { "Arpeggio", keys, 6, { { 0, 0.4, 57 }, { 0.5, 0.4, 60 }, { 1, 0.4, 64 }, { 1.5, 0.4, 69 }, { 2, 0.4, 67 }, { 2.5, 0.4, 64 }, { 3, 0.4, 60 }, { 3.5, 0.4, 59 } } },
        { "Line", keys, 7, { { 0, 0.9, 57 }, { 1, 0.4, 60 }, { 1.5, 0.4, 62 }, { 2, 1.4, 64 }, { 3.5, 0.4, 62 }, { 4, 1.6, 57 } } },
        { "Low line", keys, 5, { { 0, 0.7, 45 }, { 1, 0.2, 45 }, { 1.5, 0.4, 48 }, { 2, 0.7, 52 }, { 3, 0.8, 45 } } },
        { "Long note", keys, 7, { { 0, 5, 45 } } },
        { "Few notes", keys, 7, { { 0, 0.5, 69 }, { 1.5, 0.5, 64 }, { 3, 0.5, 67 } } },

        { "Line", bass, 4.5, { { 0, 0.4, 45 }, { 0.5, 0.2, 45 }, { 1, 0.4, 57 }, { 1.5, 0.4, 48 }, { 2, 0.7, 43 }, { 3, 0.4, 45 }, { 3.5, 0.4, 52 } } },
        { "Eighths", bass, 4, { { 0, 0.4, 45 }, { 0.5, 0.4, 45 }, { 1, 0.4, 45 }, { 1.5, 0.4, 45 }, { 2, 0.4, 41 }, { 2.5, 0.4, 41 }, { 3, 0.4, 43 }, { 3.5, 0.4, 43 } } },
        { "Octaves", bass, 4, { { 0, 0.4, 45 }, { 0.5, 0.4, 57 }, { 1, 0.4, 45 }, { 1.5, 0.4, 57 }, { 2, 0.4, 41 }, { 2.5, 0.4, 53 }, { 3, 0.4, 43 }, { 3.5, 0.4, 55 } } },
        { "Sixteenths", bass, 4, { { 0, 0.2, 45 }, { 0.25, 0.2, 45 }, { 0.5, 0.2, 57 }, { 0.75, 0.2, 45 }, { 1.25, 0.2, 48 }, { 1.5, 0.45, 45 }, { 2, 0.2, 45 },
                                   { 2.25, 0.2, 43 }, { 2.5, 0.2, 45 }, { 2.75, 0.2, 55 }, { 3, 0.2, 45 }, { 3.5, 0.4, 46 } } },
        { "Slow", bass, 8, { { 0, 2.8, 45 }, { 3, 0.8, 43 }, { 4, 3, 41 } } },
        { "Long note", bass, 6, { { 0, 5, 45 } } },
        { "High line", bass, 7, { { 0, 0.9, 57 }, { 1, 0.4, 60 }, { 1.5, 0.4, 62 }, { 2, 1.4, 64 }, { 3.5, 0.4, 62 }, { 4, 1.6, 57 } } },
        { "Hits", bass, 4, { { 0, 0.2, 45 }, { 0.75, 0.2, 45 }, { 1.5, 0.2, 52 }, { 2.5, 0.2, 45 } } },
    };
    return list;
}

int findPattern (Synth synth, const std::string& name)
{
    int first = -1;
    const auto& all = patterns();
    for (int i = 0; i < static_cast<int> (all.size()); ++i)
        if (const auto& p = all[static_cast<size_t> (i)]; p.synth == synth)
        {
            if (p.name == name)
                return i;
            if (first < 0)
                first = i;
        }
    return first;
}

} // namespace volca
