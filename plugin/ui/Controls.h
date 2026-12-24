#pragma once

#include "../Processor.h"
#include "Theme.h"

/** What the controls need from the window around them. */
class Host
{
public:
    explicit Host (VolcaMosProcessor& p) : plugin (p) {}
    virtual ~Host() = default;
    /** The line at the bottom. */
    virtual void hint (const juce::String& title, const juce::String& text) = 0;
    /** Opens the sheet with the name, note, tags and pattern of the present sound. */
    virtual void editSound() = 0;
    const theme::Inks& ink() const { return theme::inks (plugin.synth()); }
    VolcaMosProcessor& plugin;
};

/** Anything that explains itself when the mouse is over it. */
class Hinted : public juce::Component
{
public:
    Hinted (Host& h, juce::String title, juce::String text) : host (h), hintTitle (std::move (title)), hintText (std::move (text)) {}
    void mouseEnter (const juce::MouseEvent&) override { over = true; host.hint (hintTitle, hintText); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; host.hint ({}, {}); repaint(); }

protected:
    Host& host;
    juce::String hintTitle, hintText;
    bool over = false;
};

class Button : public Hinted
{
public:
    enum class Kind { plain, strong, hand };
    Button (Host& h, const juce::String& t, const juce::String& help, Kind k = Kind::plain) : Hinted (h, t, help), label (t), kind (k) { setTitle (t); setWantsKeyboardFocus (false); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    void setLabel (const juce::String& s) { if (label != s) { label = s; repaint(); } }
    void setKind (Kind k) { if (kind != k) { kind = k; repaint(); } }
    void setOn (bool b) { if (on != b) { on = b; repaint(); } }
    std::function<void()> onClick;

private:
    juce::String label;
    Kind kind;
    bool down = false, on = false;
};

/** The slim grip half-way down the edge of the list of sounds, which slides it away and back. */
class FoldArrow : public Hinted
{
public:
    explicit FoldArrow (Host&);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setOpen (bool b) { open = b; repaint(); }
    std::function<void()> onClick;

private:
    bool open = true;
};

/** A row of positions, one of which is on. */
class Selector : public Hinted
{
public:
    Selector (Host& h, const juce::String& title, const juce::String& help, juce::StringArray c) : Hinted (h, title, help), choices (std::move (c)) { setTitle (title); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void set (int i) { if (chosen != i) { chosen = i; repaint(); } }
    void setHandy (bool b) { if (handy != b) { handy = b; repaint(); } }
    std::function<void (int)> onChoose;

private:
    juce::StringArray choices;
    int chosen = 0;
    bool handy = false;
};

/** A knob for one parameter. */
class Knob : public Hinted
{
public:
    Knob (Host&, Parameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void refresh() { if (parameter.get() != shown) { shown = parameter.get(); repaint(); } }
    /** From 0, the value under the name, to 1, beside it: that leaves room for a larger knob. */
    void setRoom (float r) { room = r; repaint(); }

    Parameter& parameter;

private:
    void change (int v);
    bool isPitch() const;
    juce::String valueText() const;
    int shown;
    float from = 0.0f, room = 0.0f;
};

/** A knob or switch of the synth that only a hand can set: where this sound
    wants it, yellow as long as the synth is not known to stand there. */
class HandControl : public Hinted
{
public:
    HandControl (Host&, int hand);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void refresh();

private:
    void change (int v);
    const int hand;
    const volca::Hand& info;
    int wanted = 0;
    bool differs = false;
    float from = 0.0f;
};

/** The scenes of this volca in a row: the sounds a clip can choose. */
class SceneRow : public juce::Component
{
public:
    explicit SceneRow (Host& h) : host (h) { setTitle ("Scenes"); }
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { point (at (e.x)); }
    void mouseExit (const juce::MouseEvent&) override { point (0); }
    void mouseDown (const juce::MouseEvent&) override;
    juce::PopupMenu menu (int number);
    void refresh();
    juce::Rectangle<int> cell (int number) const;
    static juce::String help (const std::optional<volca::Patch>&, int number);

private:
    int at (int x) const;
    void point (int number);
    Host& host;
    std::array<std::optional<volca::Patch>, numScenes> shown;
    int now = 0, over = 0;
};

/** The head of a knob, pointing. `turn` is from 0 to 1 over ten hours. */
void drawKnob (juce::Graphics&, juce::Rectangle<float>, float turn, float arcFrom, juce::Colour head, juce::Colour ink, juce::Colour track);
