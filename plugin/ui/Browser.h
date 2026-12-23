#pragma once

#include "Controls.h"

/** Where the user types the name of a tag of their own, in the place of its chip. */
class TagField : public juce::TextEditor
{
public:
    explicit TagField (Host&);
    /** `accept` gets the name and returns why it cannot be: then the field stays open.
        `closed` comes after that or after Escape, and hears whether a key did it. */
    void open (const juce::String& text, std::function<juce::String (const juce::String&)> accept, std::function<void (bool byKey)> closed);
    static constexpr int width = 150;

private:
    void finish (bool keep, bool byKey);
    Host& host;
    std::function<juce::String (const juce::String&)> accept;
    std::function<void (bool)> closed;
};

/** The sounds of the synth on this track. Choosing one sends it and plays it. */
class Browser : public juce::Component, private juce::ListBoxModel, private juce::KeyListener
{
public:
    explicit Browser (Host&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    /** Goes to the next or the previous sound of those shown. */
    void step (int by);
    /** Looks at the library and the present sound again. */
    void refresh();
    void setSearch (const juce::String& s) { search.setText (s, false); filter(); }
    void toggleChip (const juce::String&);
    /** Opens or closes the tags. Closed, those that are chosen stay in sight. */
    void showTags (bool);
    bool tagsShown() const { return open; }
    int count() const { return static_cast<int> (found.size()); }
    /** Asks for the name of a new tag, and puts it on this sound. */
    void newTag (std::optional<volca::Patch>);
    void renameTag (const juce::String&);
    /** What a right click on a tag of the user, or on a sound, offers. */
    juce::PopupMenu tagMenu (const juce::String&);
    juce::PopupMenu soundMenu (int row);
    /** The save sheet may have the tag chosen. */
    std::function<void (const juce::String& from, const juce::String& to)> onTagRenamed;

private:
    enum class Kind { filter, tag, ownTag, newTag };
    struct Chip { juce::String name; juce::Rectangle<int> area; Kind kind; int count = 0; };
    int getNumRows() override { return count(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked (int, const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;

    void placeChips();
    void filter();
    bool matches (const Library::Entry&, const juce::StringArray& words) const;
    bool fits (const Library::Entry&, const juce::String& chip) const;
    juce::String about (const Chip&) const;
    void show (juce::PopupMenu);
    void openField (const juce::String& text, std::function<juce::String (const juce::String&)> accept);
    /** What the line at the bottom says about a sound. */
    void hintRow (int row);
    int turnsShown (const volca::Patch&) const;
    void choose (int row);
    const Library::Entry& entry (int row) const { return found[static_cast<size_t> (row)]; }

    Host& host;
    juce::TextEditor search;
    juce::ListBox list;
    Button tagsButton;
    bool open;
    std::vector<Chip> chips;
    juce::StringArray wanted;
    juce::StringArray seenTags; ///< the user's own, as they are among the chips
    TagField field;
    std::optional<juce::String> editing; ///< the tag that gets another name; empty for a new one
    std::vector<Library::Entry> found; ///< copies: the library may read its folder again
    int over = -1, overRow = -1;
};
