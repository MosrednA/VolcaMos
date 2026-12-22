#pragma once

#include "Patch.h"

#include <random>

namespace volca
{

/** A new sound that works with the hands as they are: only what goes over MIDI
    changes. */
Patch roll (Synth, const std::array<int, maxHands>& hands, std::mt19937&);

/** The same sound, a few steps to the side. */
Patch vary (const Patch&, std::mt19937&);

} // namespace volca
