#include "Editor.h"

namespace
{
constexpr double smallest = 0.6, largest = 2.0;
constexpr int framesPerSecond = 30;
} // namespace

Editor::Editor (VolcaMosProcessor& p) : juce::AudioProcessorEditor (p), panel (p), plugin (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (Panel::width) / Panel::height);
    setResizeLimits (juce::roundToInt (Panel::width * smallest), juce::roundToInt (Panel::height * smallest), juce::roundToInt (Panel::width * largest), juce::roundToInt (Panel::height * largest));
    openedAt = plugin.library->windowScale();
    openedAt = openedAt < smallest ? 1.0 : juce::jmin (openedAt, largest);
    setSize (juce::roundToInt (Panel::width * openedAt), juce::roundToInt (Panel::height * openedAt));
    startTimerHz (framesPerSecond);
}

Editor::~Editor()
{
    stopTimer();
    plugin.finishListening();
    if (std::abs (scale() - openedAt) > 0.002)
        plugin.library->setWindowScale (scale());
}
