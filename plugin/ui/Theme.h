#pragma once

#include "core/Volca.h"

#include <juce_audio_utils/juce_audio_utils.h>

/** The look: two woodblock prints. The volca keys is the blue one, the volca
    bass the red one, so a glance says which synth this is. Flat inks, no
    shadows. Yellow means one thing everywhere: do this with your hand. */
namespace theme
{
struct Inks
{
    juce::Colour wall;     ///< the window
    juce::Colour plate;    ///< panels on it
    juce::Colour deep;     ///< knobs and fields
    juce::Colour quiet;    ///< small text
    juce::Colour sky, haze, mountain, shade;
};
const Inks& inks (volca::Synth);

inline const juce::Colour paper { 0xfff4ead5 };
inline const juce::Colour hand { 0xffffcb3d };

/** The poster face: names of sounds and of the synths. */
juce::Font display (float height);
enum class Weight { medium, semibold };
juce::Font text (float height, Weight = Weight::semibold);

class Look : public juce::LookAndFeel_V4
{
public:
    void setInks (const Inks&);
    juce::Font getPopupMenuFont() override { return text (15.0f, Weight::medium); }
    void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override;
    void fillTextEditorBackground (juce::Graphics&, int, int, juce::TextEditor&) override;
};
} // namespace theme
