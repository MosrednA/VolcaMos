#pragma once

#include "Browser.h"

/** What the user writes with a sound: to save a new one, or to change one of theirs. */
class SaveSheet : public juce::Component
{
public:
    explicit SaveSheet (Host&);
    static constexpr int lowest = 372; ///< its height; more when there are many tags
    void open();
    void close();
    /** The sound it was opened for; another one closes it. */
    const std::string& soundName() const { return opened; }
    /** The user's own tags may have changed. */
    void showTags() { placeChips(); repaint(); }
    void tagRenamed (const juce::String& from, const juce::String& to);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    enum class Kind { tag, ownTag, newTag };
    struct Chip { juce::String tag; juce::Rectangle<int> area; Kind kind; };
    bool isOn (const Chip&) const;
    void newTag();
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
    juce::StringArray ownTags; ///< of the user's own, those this sound gets
    TagField field;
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
    static constexpr int stripHeight = 76;
    static constexpr int narrow = 732, wide = 1132; ///< beside the list of sounds, and without it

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
};

class Panel : public juce::Component, public Host, private juce::Timer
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
    /** Set by the window: the size it is shown at, and a new one (1 is as designed). */
    std::function<double()> zoom;
    std::function<void (double)> setZoom;
    /** The sizes zoom steps through. */
    static constexpr double zoomSteps[] { 0.6, 0.75, 0.9, 1.0, 1.1, 1.25, 1.5, 1.75, 2.0 };
    void zoomBy (int steps);
    /** What is not needed all the time. */
    juce::PopupMenu moreMenu();
    /** Follows the plugin; the editor calls it many times a second. */
    void refresh();
    /** Slides the list of sounds away or back; what is about the present sound takes the room. */
    void showList (bool);
    bool listShown() const { return list; }
    /** From 0, with the list, to 1, without it; between the two while it slides. */
    void setFolded (float);

    Browser browser;
    SaveSheet sheet;
    SceneRow scenes;

private:
    class Picture;
    void showSynth();
    void channelMenu();
    void timerCallback() override;
    int left() const; ///< of all that is about the present sound
    int soundWidth() const { return width - 24 - left(); }
    int between (int withList, int without) const { return juce::roundToInt (static_cast<float> (withList) + static_cast<float> (without - withList) * folded); }

    theme::Look look;
    std::unique_ptr<Face> face;
    std::unique_ptr<Picture> picture;
    FoldArrow arrow;
    Selector listen;
    Button play, channel, send, dice, variation, undo, save, more;
    volca::Patch shown;
    juce::String hintTitle, hintText;
    int seenRevision = -1, seenLibrary = -1;
    bool edited = false, list;
    float folded = 0.0f, slideFrom = 0.0f;
    double slideStart = 0.0;
};
