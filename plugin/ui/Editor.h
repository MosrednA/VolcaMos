#pragma once

#include "Panel.h"

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (VolcaMosProcessor&);
    ~Editor() override;
    void paint (juce::Graphics&) override {}
    void resized() override { panel.setTransform (juce::AffineTransform::scale (static_cast<float> (scale()))); }

    Panel panel;

private:
    void timerCallback() override { panel.refresh(); }
    double scale() const { return juce::jmin (static_cast<double> (getWidth()) / Panel::width, static_cast<double> (getHeight()) / Panel::height); }
    VolcaMosProcessor& plugin;
    double openedAt = 1.0;
};
