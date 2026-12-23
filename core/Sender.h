#pragma once

#include "Volca.h"

#include <algorithm>
#include <array>
#include <span>

namespace volca
{

/** Turns the wanted values into CCs, one at a time.

    A MIDI cable carries one message a millisecond. The CCs take half of that at
    most and keep clear of every note, so a whole preset never holds one up. */
class Sender
{
public:
    static constexpr double spacingSeconds = 0.002, guardSeconds = 0.001;

    void prepare (double rate) noexcept
    {
        spacing = spacingSeconds * rate;
        guard = guardSeconds * rate;
        next = 0.0;
        resend();
    }

    /** Sends everything again, changed or not. */
    void resend() noexcept { sent.fill (-1); }
    /** The same, but what differs goes first: for another sound in the middle of the song. */
    void repeat() noexcept { again.fill (true); }
    bool isIdle() const noexcept { return idle; }

    /** `busy` has the samples of all other messages in this block, in order.
        Nothing goes out before sample `earliest`. Calls emit (sample, cc, value). */
    template <typename Emit>
    void process (const Info& synth, const std::array<int, maxControls>& wanted, std::span<const int> busy, int earliest, int count, Emit&& emit)
    {
        next = std::max (next, static_cast<double> (earliest));
        auto other = busy.begin();
        while (true)
        {
            const int c = findChanged (synth, wanted);
            idle = c < 0;
            if (idle)
                break;
            while (other != busy.end() && *other < next + guard)
            {
                next = std::max (next, *other + guard);
                ++other;
            }
            if (next >= count)
                break;
            const auto at = static_cast<size_t> (c);
            emit (static_cast<int> (next), synth.controls[at].cc, wanted[at]);
            sent[at] = wanted[at];
            again[at] = false;
            from = c + 1;
            next += spacing;
        }
        // A message at the end of the block is still on the cable in the next one.
        if (! busy.empty())
            next = std::max (next, busy.back() + guard);
        next -= count;
    }

private:
    int findChanged (const Info& synth, const std::array<int, maxControls>& wanted) const noexcept
    {
        const int n = static_cast<int> (synth.controls.size());
        for (int i = 0; i < n; ++i) // in turn, so one moving knob does not keep the others waiting
            if (const int c = (from + i) % n; wanted[static_cast<size_t> (c)] != sent[static_cast<size_t> (c)])
                return c;
        for (int c = 0; c < n; ++c)
            if (again[static_cast<size_t> (c)])
                return c;
        return -1;
    }

    std::array<int, maxControls> sent {};
    std::array<bool, maxControls> again {};
    double spacing = 96.0, guard = 48.0, next = 0.0;
    int from = 0;
    bool idle = false;
};

} // namespace volca
