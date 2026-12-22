#pragma once

#include "core/Patch.h"

#include <juce_audio_utils/juce_audio_utils.h>

/** The sound as a woodblock print; every setting has a place in it, and moves it
    without jumps. In both, the slopes are the envelope, the light in the sky is
    how open the filter is, and the sun stands as high as the register.

    The volca keys is snow mountains by the sea: a summit for every note the
    voicing plays, snow for the filter, ridges behind for echoes, waves and wind
    for the LFO. The volca bass is a volcano: lava for the filter, a band in the
    rock for each oscillator, smoke for the LFO. */
void drawPrint (juce::Graphics&, juce::Rectangle<float>, const volca::Patch&, bool detailed, bool heard);
/** What to see in it, in a line or two. */
const char* printLegend (volca::Synth);
