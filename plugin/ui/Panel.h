#pragma once

#include "Browser.h"

/** What the user writes with a sound: to save a new one, or to change one of theirs. */
class SaveSheet : public juce::Component
{
public:
    explicit SaveSheet (Host&);
    void open();
    void close();
    /** The sound it was opened for; another one closes it. */
    const std::string& soundName() const { return opened; }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Chip { std::string tag; juce::Rectangle<int> area; };
    void placeChips();
    void save (bool asNew);
    void nameChanged();
    void showPattern();
    Label label() const;
    Host& host;
    juce::TextEditor name, note;
    Button keep, copy, cancel;
    std::unique_ptr<Selector> pattern;
    std::vector<std::string> patternNames;
    std::string opened, play;
    std::optional<Library::Entry> mine; ///< the user's sound that is being changed
    std::vector<Chip> chips;
    std::vector<std::string> tags;
    juce::String problem;
};

/** The face of one volca: what is set by hand, and under it the selectors and knobs. */
class Face : public juce::Component
{
public:
    explicit Face (Host&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    /** Without the knobs only the strip of what is set by hand is left. */
    void showKnobs (bool);
    static constexpr int stripHeight = 76;

private:
    struct Section { juce::String title; std::vector<Knob*> knobs; juce::Rectangle<int> area; };
    struct Row { std::vector<Section> sections; };
    Host& host;
    const volca::Synth synth;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<HandControl>> hands;
    struct Choice { std::unique_ptr<Selector> selector; Parameter* parameter; };
    std::vector<Choice> selectors;
    std::vector<Row> rows;
    Button done, tune;
    int turns = -1;
    bool knobsShown = true;
};

class Panel : public juce::Component, public Host
{
public:
    static constexpr int width = 1180, height = 772;
    explicit Panel (VolcaMosProcessor&);
    ~Panel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void hint (const juce::String& title, const juce::String& text) override;
    void editSound() override { sheet.open(); }
    void setView (View);
    /** What is not needed all the time. */
    juce::PopupMenu moreMenu();
    /** Follows the plugin; the editor calls it many times a second. */
    void refresh();

    Browser browser;
    SaveSheet sheet;

private:
    class Picture;
    void showSynth();
    void channelMenu();
    void paintLine (juce::Graphics&, const juce::String& name);
    void paintWords (juce::Graphics&, const juce::String& name);
    void paintCredits (juce::Graphics&, juce::Rectangle<int>, const juce::String& name, juce::Justification);
    void paintHint (juce::Graphics&);

    theme::Look look;
    std::unique_ptr<Face> face;
    std::unique_ptr<Picture> picture;
    Selector views, listen;
    Button play, channel, send, previous, next, dice, variation, undo, save, more;
    View view;
    juce::Rectangle<int> wordsArea; ///< where the name and note go
    volca::Patch shown;
    juce::String hintTitle, hintText;
    int seenRevision = -1, seenLibrary = -1;
    bool edited = false;
};
