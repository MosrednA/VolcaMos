#include "Controls.h"

#include "Print.h"

using namespace volca;

void drawKnob (juce::Graphics& g, juce::Rectangle<float> r, float turn, float arcFrom, juce::Colour head, juce::Colour ink, juce::Colour track)
{
    constexpr float start = -juce::MathConstants<float>::pi * 5.0f / 6.0f, sweep = juce::MathConstants<float>::pi * 5.0f / 3.0f; // 7 to 5 o'clock
    const auto c = r.getCentre();
    const float radius = r.getWidth() * 0.5f, band = radius * 0.17f, angle = start + sweep * turn;
    const auto arc = [&] (float a, float b, juce::Colour colour)
    {
        juce::Path path;
        path.addCentredArc (c.x, c.y, radius - band * 0.5f, radius - band * 0.5f, 0.0f, a, b, true);
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (band));
    };
    arc (start, start + sweep, track);
    if (std::abs (turn - arcFrom) > 0.001f)
        arc (start + sweep * juce::jmin (turn, arcFrom), start + sweep * juce::jmax (turn, arcFrom), ink);
    const float inner = radius - band * 1.7f;
    g.setColour (head);
    g.fillEllipse (juce::Rectangle<float> (inner * 2.0f, inner * 2.0f).withCentre (c));
    juce::Path pointer;
    const float wide = inner * 0.26f;
    pointer.addRectangle (-wide * 0.5f, -inner, wide, inner * 0.72f);
    g.setColour (ink);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c));
}

void Button::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto& ink = host.ink();
    const auto fill = kind == Kind::hand ? theme::hand : kind == Kind::strong || on ? theme::paper : ink.plate;
    g.setColour (! isEnabled() ? fill.withAlpha (0.35f) : down ? fill.darker (0.15f) : over ? fill.brighter (0.08f) : fill);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour ((kind == Kind::plain && ! on ? theme::paper : ink.deep).withAlpha (isEnabled() ? 1.0f : 0.45f));
    g.setFont (theme::text (15.0f));
    g.drawText (label, r, juce::Justification::centred, false);
}

void Button::mouseUp (const juce::MouseEvent& e)
{
    down = false;
    repaint();
    if (isEnabled() && getLocalBounds().contains (e.getPosition()) && onClick)
        onClick();
}

FoldArrow::FoldArrow (Host& h) : Hinted (h, "The list of sounds", "Slides it away for a larger synth, or back. Up and down go on to the next sound without it too. Key L.")
{
    setTitle ("The list of sounds");
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void FoldArrow::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().withTrimmedRight (4.0f); // easier to hit than it looks
    g.setColour (over ? theme::paper : host.ink().plate);
    g.fillRoundedRectangle (r, 5.0f);
    const auto c = r.getCentre();
    const float x = open ? 2.0f : -2.0f;
    juce::Path arrow;
    arrow.startNewSubPath (c.x + x, c.y - 4.5f);
    arrow.lineTo (c.x - x, c.y);
    arrow.lineTo (c.x + x, c.y + 4.5f);
    g.setColour (over ? host.ink().deep : theme::paper);
    g.strokePath (arrow, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void FoldArrow::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()) && onClick)
        onClick();
}

void Selector::paint (juce::Graphics& g)
{
    const auto& ink = host.ink();
    auto r = getLocalBounds().toFloat();
    g.setColour (ink.deep);
    g.fillRoundedRectangle (r, 4.0f);
    const float w = r.getWidth() / static_cast<float> (choices.size());
    for (int i = 0; i < choices.size(); ++i)
    {
        const auto cell = r.removeFromLeft (w).reduced (2.0f);
        if (i == chosen)
        {
            g.setColour (handy ? theme::hand : theme::paper);
            g.fillRoundedRectangle (cell, 3.0f);
        }
        g.setColour (i == chosen ? ink.deep : theme::paper.withAlpha (0.8f));
        g.setFont (theme::text (14.5f));
        g.drawFittedText (choices[i], cell.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

void Selector::mouseDown (const juce::MouseEvent& e)
{
    const int i = juce::jlimit (0, choices.size() - 1, e.x * choices.size() / juce::jmax (1, getWidth()));
    if (onChoose)
        onChoose (i);
}

Knob::Knob (Host& h, Parameter& p) : Hinted (h, p.getName (64), p.info.help), parameter (p), shown (p.get()) { setTitle (p.getName (64)); }

void Knob::paint (juce::Graphics& g)
{
    const auto& ink = host.ink();
    auto r = getLocalBounds().toFloat();
    const juce::String nameText (parameter.info.name), number = valueText();
    const auto nameFont = theme::text (15.0f), valueFont = theme::text (14.0f, theme::Weight::medium);
    constexpr float line = 18.0f, space = 7.0f;
    const float aside = room * 0.5f; // both move half of the other's width, so that together they stay in the middle
    const auto value = r.removeFromBottom (line).translated (aside * (juce::GlyphArrangement::getStringWidth (nameFont, nameText) + space), 0.0f);
    const auto name = value.withX (r.getX() - aside * (juce::GlyphArrangement::getStringWidth (valueFont, number) + space)).translated (0.0f, -line * (1.0f - room));
    r.removeFromBottom (line * (1.0f - room));
    const float size = juce::jmin (r.getWidth(), r.getHeight()) - 4.0f;
    const bool middle = isPitch();
    drawKnob (g, r.withSizeKeepingCentre (size, size), parameter.toNorm (shown), middle ? parameter.toNorm (bass::inTune) : 0.0f, over ? ink.deep.brighter (0.12f) : ink.deep, theme::paper, ink.wall.interpolatedWith (ink.deep, 0.55f));
    g.setColour (theme::paper);
    g.setFont (nameFont);
    g.drawText (nameText, name, juce::Justification::centred, false);
    g.setColour (ink.quiet);
    g.setFont (valueFont);
    g.drawText (number, value, juce::Justification::centred, false);
}

bool Knob::isPitch() const { return parameter.synth == Synth::bass && parameter.control >= bass::pitch1 && parameter.control <= bass::pitch3; }

juce::String Knob::valueText() const { return isPitch() ? juce::String (bass::tuningText (shown)) : juce::String (shown); }

void Knob::change (int v)
{
    v = juce::jlimit (0, parameter.info.last(), v);
    if (v != parameter.get())
        parameter.set (v);
    refresh();
}

void Knob::mouseDown (const juce::MouseEvent&)
{
    host.plugin.remember();
    parameter.beginChangeGesture();
    from = static_cast<float> (parameter.get());
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    change (juce::roundToInt (from + static_cast<float> (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * (e.mods.isShiftDown() ? 0.15f : 0.7f)));
}

void Knob::mouseUp (const juce::MouseEvent&) { parameter.endChangeGesture(); }

void Knob::mouseDoubleClick (const juce::MouseEvent&) { change (parameter.info.initial); }

void Knob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    host.plugin.remember();
    parameter.beginChangeGesture();
    change (parameter.get() + (wheel.deltaY > 0.0f ? 2 : -2));
    parameter.endChangeGesture();
}

HandControl::HandControl (Host& h, int i)
    : Hinted (h, volca::info (h.plugin.synth()).hands[static_cast<size_t> (i)].name, juce::String ("Only on the synth itself. ") + volca::info (h.plugin.synth()).hands[static_cast<size_t> (i)].how),
      hand (i),
      info (volca::info (h.plugin.synth()).hands[static_cast<size_t> (i)])
{
    setTitle (juce::String (info.name) + ", by hand");
    refresh();
}

void HandControl::refresh()
{
    const auto p = host.plugin.capture();
    const int now = p.hand[static_cast<size_t> (hand)];
    const bool other = host.plugin.library->handNow (p.synth, hand) != now;
    if (now != wanted || other != differs)
        repaint();
    wanted = now;
    differs = other;
}

void HandControl::paint (juce::Graphics& g)
{
    const auto& ink = host.ink();
    auto r = getLocalBounds().toFloat();
    const auto colour = differs ? theme::hand : ink.quiet;
    if (info.choices.empty())
    {
        const auto dial = r.removeFromLeft (r.getHeight()).reduced (2.0f);
        drawKnob (g, dial, static_cast<float> (wanted) / static_cast<float> (Hand::lastOnClock), 0.0f, ink.deep, colour, ink.wall.interpolatedWith (ink.deep, 0.55f));
        r.removeFromLeft (8.0f);
        g.setColour (theme::paper);
        g.setFont (theme::text (14.5f));
        g.drawText (info.label, r.removeFromTop (r.getHeight() * 0.5f), juce::Justification::bottomLeft, false);
        g.setColour (colour);
        g.setFont (theme::text (17.0f));
        g.drawText (juce::String (handText (info, wanted)), r, juce::Justification::topLeft, false);
        return;
    }
    if (differs)
    {
        g.setColour (theme::hand);
        g.fillRoundedRectangle (r, 4.0f);
    }
    else
    {
        g.setColour (ink.deep);
        g.fillRoundedRectangle (r, 4.0f);
    }
    r = r.reduced (1.0f, 4.0f);
    g.setColour (differs ? ink.deep : ink.quiet);
    g.setFont (theme::text (12.5f, theme::Weight::medium));
    g.drawText (info.label, r.removeFromTop (r.getHeight() * 0.45f), juce::Justification::centred, false);
    g.setColour (differs ? ink.deep : theme::paper);
    g.setFont (theme::text (15.0f));
    g.drawText (info.choices[static_cast<size_t> (wanted)], r, juce::Justification::centred, false);
}

/** The user tells where it stands on the synth: that is how the sound wants it from now on. */
void HandControl::change (int v)
{
    host.plugin.setHand (hand, juce::jlimit (0, info.last(), v));
    host.plugin.library->setHandNow (host.plugin.synth(), hand, juce::jlimit (0, info.last(), v));
    refresh();
}

void HandControl::mouseDown (const juce::MouseEvent&)
{
    host.plugin.remember();
    from = static_cast<float> (wanted);
    if (! info.choices.empty())
        change ((wanted + 1) % static_cast<int> (info.choices.size()));
}

void HandControl::mouseDrag (const juce::MouseEvent& e)
{
    if (info.choices.empty())
        change (juce::roundToInt (from + static_cast<float> (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * 0.12f));
}

//==============================================================================
namespace { constexpr int sceneLabel = 58, sceneGap = 4; }

juce::Rectangle<int> SceneRow::cell (int number) const
{
    const float step = static_cast<float> (getWidth() - sceneLabel + sceneGap) / numScenes;
    const int x = juce::roundToInt (step * static_cast<float> (number - 1)), next = juce::roundToInt (step * static_cast<float> (number));
    return { sceneLabel + x, 0, next - x - sceneGap, getHeight() };
}

int SceneRow::at (int x) const
{
    for (int n = 1; n <= numScenes; ++n)
        if (const auto c = cell (n); x >= c.getX() && x < c.getRight())
            return n;
    return 0;
}

juce::String SceneRow::help (const std::optional<volca::Patch>& sound, int number)
{
    const auto how = "CC " + juce::String (sceneCC) + " with value " + juce::String (number) + " in a clip, or the parameter Scene, chooses it.";
    return sound ? juce::String::fromUTF8 (sound->name.c_str()) + ". " + how + " Right-click to change it."
                 : "Empty. Click to put this sound here. " + how;
}

void SceneRow::point (int number)
{
    if (over == number)
        return;
    over = number;
    number == 0 ? host.hint ({}, {}) : host.hint ("Scene " + juce::String (number), help (shown[static_cast<size_t> (number - 1)], number));
    repaint();
}

void SceneRow::refresh()
{
    bool changed = std::exchange (now, host.plugin.scene()) != host.plugin.scene();
    for (int n = 1; n <= numScenes; ++n)
        if (auto sound = host.plugin.sceneSound (n); sound != shown[static_cast<size_t> (n - 1)])
        {
            shown[static_cast<size_t> (n - 1)] = std::move (sound);
            changed = true;
        }
    if (changed)
        repaint();
}

juce::PopupMenu SceneRow::menu (int number)
{
    juce::PopupMenu m;
    const bool filled = host.plugin.sceneSound (number).has_value();
    m.addItem ("Put this sound in scene " + juce::String (number), [this, number] { host.plugin.keepScene (number); });
    m.addItem ("Empty scene " + juce::String (number), filled, false, [this, number] { host.plugin.clearScene (number); });
    m.setLookAndFeel (&getLookAndFeel());
    return m;
}

void SceneRow::mouseDown (const juce::MouseEvent& e)
{
    const int number = at (e.x);
    if (number == 0)
        return;
    if (e.mods.isPopupMenu())
        menu (number).showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cell (number))).withParentComponent (getTopLevelComponent()));
    else if (host.plugin.sceneSound (number))
        host.plugin.chooseScene (number);
    else
        host.plugin.keepScene (number);
    refresh();
    over = 0;
    point (number); // what it says is different now
}

void SceneRow::paint (juce::Graphics& g)
{
    const auto& ink = host.ink();
    g.setFont (theme::text (14.0f));
    g.setColour (ink.quiet);
    g.drawText ("Scenes", 0, 0, sceneLabel, getHeight(), juce::Justification::centredLeft, false);
    for (int n = 1; n <= numScenes; ++n)
    {
        const auto r = cell (n).toFloat();
        const auto& sound = shown[static_cast<size_t> (n - 1)];
        juce::Path shape;
        shape.addRoundedRectangle (r, 4.0f);
        g.setColour (ink.plate);
        g.fillPath (shape);
        if (sound)
        {
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (shape);
            drawPrint (g, r, *sound, false, false);
        }
        const auto tag = sound ? r.withWidth (n > 9 ? 17.0f : 12.0f).withHeight (14.0f) : r;
        if (sound)
        {
            g.setColour (n == now ? theme::paper : ink.deep);
            g.fillRect (tag);
        }
        g.setColour (! sound ? ink.quiet : n == now ? ink.deep : theme::paper);
        g.setFont (theme::text (sound ? 12.0f : 14.0f));
        g.drawText (juce::String (n), tag, juce::Justification::centred, false);
        if ((sound && n == now) || n == over)
        {
            g.setColour (n == now ? theme::paper : ink.quiet);
            g.drawRoundedRectangle (r.reduced (1.0f), 3.0f, 2.0f);
        }
    }
}
