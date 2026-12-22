#include "Theme.h"

#include "Fonts.h"

namespace theme
{

const Inks& inks (volca::Synth s)
{
    static const Inks keys { juce::Colour (0xff1b3a5c), juce::Colour (0xff234a70), juce::Colour (0xff122a45), juce::Colour (0xffa9c3d8),
                             juce::Colour (0xff3f86ad), juce::Colour (0xffe6dcc0), juce::Colour (0xff1d4f7a), juce::Colour (0xff143a5e) };
    static const Inks bass { juce::Colour (0xff5e211b), juce::Colour (0xff762c23), juce::Colour (0xff3d1310), juce::Colour (0xffe3b5a0),
                             juce::Colour (0xff2f7480), juce::Colour (0xfff0d3a4), juce::Colour (0xffb8432c), juce::Colour (0xff8a2c20) };
    return s == volca::Synth::keys ? keys : bass;
}

juce::Font display (float height)
{
    static const auto face = juce::Typeface::createSystemTypefaceFor (fonts::DelaGothicOneLatin_ttf, fonts::DelaGothicOneLatin_ttfSize);
    return juce::Font (juce::FontOptions (face).withHeight (height));
}

juce::Font text (float height, Weight weight)
{
    static const juce::Typeface::Ptr faces[] { juce::Typeface::createSystemTypefaceFor (fonts::BarlowMedium_ttf, fonts::BarlowMedium_ttfSize),
                                               juce::Typeface::createSystemTypefaceFor (fonts::BarlowSemiBold_ttf, fonts::BarlowSemiBold_ttfSize) };
    return juce::Font (juce::FontOptions (faces[static_cast<int> (weight)]).withHeight (height));
}

void Look::setInks (const Inks& i)
{
    setColour (juce::PopupMenu::backgroundColourId, i.deep);
    setColour (juce::PopupMenu::textColourId, paper);
    setColour (juce::PopupMenu::headerTextColourId, i.quiet);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, i.plate);
    setColour (juce::PopupMenu::highlightedTextColourId, paper);
    setColour (juce::TextEditor::backgroundColourId, i.deep);
    setColour (juce::TextEditor::textColourId, paper);
    setColour (juce::TextEditor::highlightColourId, i.sky);
    setColour (juce::TextEditor::highlightedTextColourId, paper);
    setColour (juce::TextEditor::focusedOutlineColourId, paper);
    setColour (juce::TextEditor::outlineColourId, i.deep);
    setColour (juce::CaretComponent::caretColourId, paper);
    setColour (juce::ScrollBar::thumbColourId, i.quiet.withAlpha (0.5f));
}

void Look::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& t)
{
    g.setColour (t.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (juce::Rectangle<int> (w, h).toFloat(), 4.0f);
}

void Look::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& t)
{
    if (! t.hasKeyboardFocus (true))
        return;
    g.setColour (paper);
    g.drawRoundedRectangle (juce::Rectangle<int> (w, h).toFloat().reduced (0.75f), 4.0f, 1.5f);
}

} // namespace theme
