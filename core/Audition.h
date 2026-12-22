#pragma once

#include "Volca.h"

#include <array>
#include <atomic>
#include <string>
#include <vector>

namespace volca
{

struct Note { double beat, length; int pitch; };

/** A few bars to hear a sound with. */
struct Pattern
{
    struct Event { double beat; int pitch; bool on; };
    Pattern (const char* name, Synth, double beats, std::vector<Note>);

    const char* name;
    Synth synth;
    double beats;
    std::vector<Event> events; ///< in order; a note ends before another starts
};

const std::vector<Pattern>& patterns();
/** The pattern of that name for this synth, or the synth's first. */
int findPattern (Synth, const std::string& name);

/** Plays a pattern on the audio thread and remembers which notes are down, so
    that every one of them gets its end. */
class Audition
{
public:
    // From any thread
    void start (int pattern) noexcept { wantedPattern.store (pattern); ++requests; }
    void stop() noexcept { start (-1); }
    void setLoop (bool b) noexcept { loop.store (b); }
    /** False once the last note has ended and nothing is waiting to play. */
    bool isActive() const noexcept { return active.load(); }

    // On the audio thread
    /** `ready` holds the start back until the sound has arrived. Calls
        emit (sample, pitch, isOn). */
    template <typename Emit>
    void process (int count, double samplesPerBeat, bool ready, Emit&& emit)
    {
        if (const int r = requests.load(); r != served)
        {
            served = r;
            release (emit);
            playing = -1;
            waiting = wantedPattern.load();
        }
        else if (waiting >= 0 && ready)
        {
            playing = waiting;
            waiting = -1;
            position = 0.0;
            next = 0;
        }
        if (playing >= 0)
            run (count, samplesPerBeat, emit);
        active.store (playing >= 0 || waiting >= 0 || held > 0 || requests.load() != served);
    }

    /** Ends the notes that are down; what was asked for still comes. */
    template <typename Emit>
    void endNotes (Emit&& emit)
    {
        release (emit);
        playing = -1;
    }

    /** Ends the notes and forgets what was asked for. */
    template <typename Emit>
    void cancel (Emit&& emit)
    {
        served = requests.load();
        endNotes (emit);
        waiting = -1;
        active.store (false);
    }

private:
    template <typename Emit>
    void run (int count, double samplesPerBeat, Emit&& emit)
    {
        const auto& p = patterns()[static_cast<size_t> (playing)];
        const double end = p.beats * samplesPerBeat;
        double start = 0.0; // of this round, in this block
        while (true)
        {
            while (next < p.events.size())
            {
                const auto& e = p.events[next];
                const double at = start + e.beat * samplesPerBeat - position;
                if (at >= count)
                    break;
                emit (static_cast<int> (at > 0.0 ? at : 0.0), e.pitch, e.on);
                down[static_cast<size_t> (e.pitch)] = e.on;
                held += e.on ? 1 : -1;
                ++next;
            }
            if (start + end - position >= count)
                break;
            if (! loop.load())
            {
                playing = -1;
                return;
            }
            start += end;
            next = 0;
        }
        position += count - start;
    }

    template <typename Emit>
    void release (Emit&& emit)
    {
        for (size_t pitch = 0; held > 0 && pitch < down.size(); ++pitch)
            if (down[pitch])
            {
                emit (0, static_cast<int> (pitch), false);
                down[pitch] = false;
                --held;
            }
    }

    std::atomic<int> wantedPattern { -1 }, requests { 0 };
    std::atomic<bool> loop { false }, active { false };
    std::array<bool, 128> down {};
    int served = 0, waiting = -1, playing = -1, held = 0;
    size_t next = 0;
    double position = 0.0;
};

} // namespace volca
