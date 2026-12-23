#pragma once

#include "Controls.h"

/** The sounds of the synth on this track, as a list or as a gallery of their
    pictures. Choosing one sends it and plays it. */
class Browser : public juce::Component, private juce::ListBoxModel, private juce::KeyListener
{
public:
    explicit Browser (Host&);
    ~Browser() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    /** Goes to the next or the previous sound of those shown. */
    void step (int by);
    /** The arrows up and down: the next sound of the list, the next row of the gallery. */
    void stepRow (int by);
    void showGallery (bool);
    bool isGallery() const { return gallery; }
    /** Looks at the library and the present sound again. */
    void refresh();
    void setSearch (const juce::String& s) { search.setText (s, false); filter(); }
    void toggleChip (const juce::String&);
    /** Opens or closes the tags. Closed, those that are chosen stay in sight. */
    void showTags (bool);
    bool tagsShown() const { return open; }
    int count() const { return static_cast<int> (found.size()); }

private:
    class Card;
    static constexpr int columns = 6;
    struct Chip { juce::String name; juce::Rectangle<int> area; int count = 0; bool special = false; };
    int getNumRows() override { return count(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked (int, const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;

    void placeChips();
    void placeCards();
    void showChosenCard();
    void filter();
    bool matches (const Library::Entry&, const juce::StringArray& words) const;
    bool fits (const Library::Entry&, const juce::String& chip) const;
    void rowMenu (int row);
    /** What the line at the bottom says about a sound. */
    void hintRow (int row);
    int turnsShown (const volca::Patch&) const;
    void choose (int row);
    const Library::Entry& entry (int row) const { return found[static_cast<size_t> (row)]; }

    Host& host;
    juce::TextEditor search;
    juce::ListBox list;
    juce::Viewport wall;
    juce::Component cardHolder;
    std::vector<std::unique_ptr<Card>> cards;
    bool gallery = false;
    int chosenCard = -1;
    Button tagsButton;
    bool open;
    std::vector<Chip> chips;
    juce::StringArray wanted;
    std::vector<Library::Entry> found; ///< copies: the library may read its folder again
    int over = -1, overRow = -1;
};
