#include "Browser.h"

#include "Print.h"

using namespace volca;

namespace
{
const juce::String favourites { "Favourites" }, yours { "Yours" }, handsOff { "Hands off" }, own { "VolcaMos" }, foundOnline { "Found online" };
constexpr int chipHeight = 24, searchWidth = 372, cardGap = 10, cardText = 42;

/** How many controls have to be set by hand. */
void drawTurns (juce::Graphics& g, juce::Rectangle<float> mark, int turns, juce::Colour ink)
{
    g.setColour (theme::hand);
    g.fillEllipse (mark);
    g.setColour (ink);
    g.setFont (theme::text (13.0f));
    g.drawText (juce::String (turns), mark, juce::Justification::centred, false);
}

void drawStar (juce::Graphics& g, juce::Point<float> centre, bool favourite, bool chosen, const theme::Inks& ink)
{
    juce::Path star;
    star.addStar (centre, 5, 3.2f, 7.4f);
    g.setColour (chosen ? ink.deep.withAlpha (favourite ? 1.0f : 0.35f) : favourite ? theme::paper : ink.quiet.withAlpha (0.4f));
    favourite ? g.fillPath (star) : g.strokePath (star, juce::PathStrokeType (1.2f));
}

juce::String tagsOf (const Patch& p)
{
    juce::StringArray tags;
    for (const auto& t : p.tags)
        tags.add (juce::String (t));
    return tags.joinIntoString ("  ");
}
} // namespace

/** One sound in the gallery. It keeps its own picture, so that walking through them draws only two again. */
class Browser::Card : public juce::Component
{
public:
    explicit Card (Browser& b) : browser (b) { setBufferedToImage (true); }
    void show (int r, const Library::Entry& e, bool isChosen, bool isFavourite, int toTurn)
    {
        row = r;
        if (patch == e.patch && maker == e.maker() && chosen == isChosen && favourite == isFavourite && turns == toTurn)
            return;
        patch = e.patch;
        maker = e.maker();
        chosen = isChosen;
        favourite = isFavourite;
        turns = toTurn;
        setTitle (e.name());
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto& ink = browser.host.ink();
        auto r = getLocalBounds().toFloat();
        g.setColour (chosen ? theme::paper : over ? ink.plate.brighter (0.08f) : ink.plate);
        g.fillRoundedRectangle (r, 6.0f);
        auto text = r.removeFromBottom (static_cast<float> (cardText)).reduced (8.0f, 3.0f);
        const auto picture = r.withTrimmedLeft (4.0f).withTrimmedRight (4.0f).withTrimmedTop (4.0f);
        {
            juce::Graphics::ScopedSaveState saved (g);
            juce::Path frame;
            frame.addRoundedRectangle (picture, 4.0f);
            g.reduceClipRegion (frame);
            drawPrint (g, picture, patch, false, false);
        }
        if (turns > 0)
            drawTurns (g, juce::Rectangle<float> (19.0f, 19.0f).withPosition (picture.getRight() - 24.0f, picture.getY() + 5.0f), turns, ink.deep);
        drawStar (g, text.removeFromRight (16.0f).withHeight (20.0f).getCentre(), favourite, chosen, ink);
        g.setColour (chosen ? ink.deep : theme::paper);
        g.setFont (theme::text (15.5f));
        g.drawText (juce::String::fromUTF8 (patch.name.c_str()), text.removeFromTop (20.0f), juce::Justification::centredLeft, true);
        g.setColour (chosen ? ink.deep.withAlpha (0.75f) : ink.quiet);
        g.setFont (theme::text (13.0f, theme::Weight::medium));
        g.drawText (maker == "VolcaMos" ? tagsOf (patch) : maker, text, juce::Justification::centredLeft, true);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            browser.rowMenu (row);
        else if (e.x > getWidth() - 28 && e.y > getHeight() - cardText)
            browser.host.plugin.library->toggleFavourite (Patch (patch));
        else
            browser.choose (row);
    }
    void mouseEnter (const juce::MouseEvent&) override
    {
        over = true;
        browser.hintRow (row);
        repaint();
    }
    void mouseExit (const juce::MouseEvent&) override
    {
        over = false;
        browser.host.hint ({}, {});
        repaint();
    }

private:
    Browser& browser;
    Patch patch { Synth::keys };
    juce::String maker;
    int row = 0, turns = 0;
    bool chosen = false, favourite = false, over = false;
};

Browser::Browser (Host& h)
    : host (h), list ("Sounds", this), tagsButton (h, "Tags", "Shows the tags, to narrow the list down to basses, dark sounds, echoes and so on. Key T."), open (h.plugin.library->tagsShown())
{
    tagsButton.onClick = [this] { showTags (! open); };
    tagsButton.setOn (open);
    addAndMakeVisible (tagsButton);
    search.setFont (theme::text (16.0f, theme::Weight::medium));
    search.setIndents (12, 8);
    search.onTextChange = [this] { filter(); };
    search.addKeyListener (this);
    search.setTitle ("Search sounds");
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setRowHeight (42);
    list.getViewport()->setScrollBarThickness (8);
    list.setWantsKeyboardFocus (false);
    list.addMouseListener (this, true);
    addAndMakeVisible (search);
    addAndMakeVisible (list);
    wall.setViewedComponent (&cardHolder, false);
    wall.setScrollBarThickness (8);
    wall.setScrollBarsShown (true, false);
    wall.setWantsKeyboardFocus (false);
    addChildComponent (wall);
}

Browser::~Browser() = default;

void Browser::showGallery (bool b)
{
    if (gallery == b)
        return;
    gallery = b;
    list.setVisible (! gallery);
    wall.setVisible (gallery);
    resized();
    filter();
}

/** Six in a row, one card for each sound that is shown. */
void Browser::placeCards()
{
    while (cards.size() > (gallery ? found.size() : 0))
        cards.pop_back();
    if (! gallery)
        return;
    const auto now = host.plugin.capture().name;
    const int w = (wall.getWidth() - 14 - (columns - 1) * cardGap) / columns, h = w * 214 / 408 + cardText;
    int chosen = -1;
    for (int i = 0; i < count(); ++i)
    {
        if (i == static_cast<int> (cards.size()))
        {
            cards.push_back (std::make_unique<Card> (*this));
            cardHolder.addAndMakeVisible (*cards.back());
        }
        const auto& e = entry (i);
        auto& card = *cards[static_cast<size_t> (i)];
        card.setBounds (i % columns * (w + cardGap), i / columns * (h + cardGap), w, h);
        card.show (i, e, e.patch.name == now, host.plugin.library->isFavourite (e.patch), turnsShown (e.patch));
        if (e.patch.name == now)
            chosen = i;
    }
    cardHolder.setSize (wall.getWidth() - 8, juce::jmax (1, (count() + columns - 1) / columns * (h + cardGap)));
    if (chosen != std::exchange (chosenCard, chosen))
        showChosenCard();
}

void Browser::showChosenCard()
{
    if (chosenCard < 0)
        return;
    const auto card = cards[static_cast<size_t> (chosenCard)]->getBounds();
    const int y = wall.getViewPositionY(), seen = wall.getViewHeight();
    if (card.getY() < y)
        wall.setViewPosition (0, card.getY());
    else if (card.getBottom() > y + seen)
        wall.setViewPosition (0, card.getBottom() - seen);
}

void Browser::resized()
{
    const int w = juce::jmin (searchWidth, getWidth());
    search.setBounds (0, 0, w - 72, 36);
    tagsButton.setBounds (w - 66, 0, 66, 36);
    placeChips();
    chosenCard = -1; // brings the present sound into sight
    placeCards();
}

void Browser::placeChips()
{
    chips.clear();
    over = -1;
    int x = gallery ? searchWidth + 14 : 0, y = gallery ? 6 : 46; // the gallery has room for these beside the search
    const auto add = [&] (const juce::String& name, bool special)
    {
        const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::text (14.0f), name)) + 18;
        if (x + w > getWidth())
        {
            x = 0;
            y = juce::jmax (46, y + chipHeight + 5);
        }
        chips.push_back ({ name, { x, y, w, chipHeight }, 0, special });
        x += w + 5;
    };
    for (const auto& name : { handsOff, favourites, own, foundOnline, yours })
        add (name, true);
    if (gallery)
        x = getWidth(); // the tags start on a line of their own
    for (const auto& group : tagGroups())
        for (const auto* tag : group.tags)
            if (open || wanted.contains (tag))
                add (tag, false);
    y = juce::jmax (46, y + chipHeight + 10);
    list.setBounds (0, y, getWidth(), getHeight() - y);
    wall.setBounds (list.getBounds());
}

bool Browser::fits (const Library::Entry& e, const juce::String& chip) const
{
    if (chip == favourites)
        return host.plugin.library->isFavourite (e.patch);
    if (chip == yours)
        return e.isUser();
    if (chip == own)
        return e.origin == Library::Origin::own;
    if (chip == foundOnline)
        return e.origin == Library::Origin::found;
    if (chip == handsOff)
        return host.plugin.library->toTurn (e.patch) == 0;
    return e.patch.hasTag (chip.toStdString());
}

bool Browser::matches (const Library::Entry& e, const juce::StringArray& words) const
{
    if (e.patch.synth != host.plugin.synth())
        return false;
    juce::String text = e.name() + " " + e.maker() + " " + juce::String::fromUTF8 (e.patch.note.c_str());
    for (const auto& tag : e.patch.tags)
        text << " " << juce::String (tag);
    return std::all_of (words.begin(), words.end(), [&] (const juce::String& w) { return text.containsIgnoreCase (w); })
        && std::all_of (wanted.begin(), wanted.end(), [&] (const juce::String& chip) { return fits (e, chip); });
}

void Browser::filter()
{
    const auto words = juce::StringArray::fromTokens (search.getText(), " ", {});
    found.clear();
    for (auto& chip : chips)
        chip.count = 0;
    for (const auto& e : host.plugin.library->entries())
        if (matches (e, words))
        {
            found.push_back (e);
            for (auto& chip : chips)
                chip.count += fits (e, chip.name) ? 1 : 0;
        }
    search.setTextToShowWhenEmpty ("Search " + juce::String (info (host.plugin.synth()).name) + " sounds", host.ink().quiet);
    search.applyColourToAllText (theme::paper);
    list.updateContent();
    const auto now = host.plugin.capture();
    list.deselectAllRows();
    for (int r = 0; r < getNumRows(); ++r)
        if (entry (r).patch.name == now.name)
            list.selectRow (r);
    list.repaint();
    placeCards();
    repaint();
}

void Browser::refresh() { filter(); }

void Browser::toggleChip (const juce::String& name)
{
    if (wanted.contains (name))
        wanted.removeString (name);
    else
        wanted.add (name);
    placeChips();
    filter();
}

void Browser::showTags (bool b)
{
    open = b;
    tagsButton.setOn (open);
    host.plugin.library->setTagsShown (open);
    placeChips();
    filter();
}

void Browser::choose (int row)
{
    if (row < 0 || row >= getNumRows())
        return;
    list.selectRow (row);
    host.plugin.load (entry (row).patch);
}

void Browser::step (int by)
{
    if (found.empty())
        return;
    const auto now = host.plugin.capture().name;
    int at = -1;
    for (int r = 0; r < getNumRows(); ++r)
        if (entry (r).patch.name == now)
            at = r;
    choose (at < 0 ? 0 : juce::jlimit (0, getNumRows() - 1, at + by));
}

void Browser::stepRow (int by)
{
    if (! gallery || chosenCard < 0)
        return step (by);
    const int last = count() - 1, to = chosenCard + by * columns;
    if (to >= 0 && to <= last)
        choose (to);
    else if (to > last && chosenCard / columns < last / columns) // the last row is not full
        choose (last);
}

bool Browser::keyPressed (const juce::KeyPress& k, juce::Component*)
{
    if (k == juce::KeyPress::downKey || k == juce::KeyPress::upKey)
        stepRow (k == juce::KeyPress::downKey ? 1 : -1);
    else if (k == juce::KeyPress::returnKey)
        host.plugin.play();
    else if (k == juce::KeyPress::escapeKey)
    {
        search.setText ({}, true);
        if (auto* parent = getParentComponent())
            parent->grabKeyboardFocus();
    }
    else
        return false;
    return true;
}

void Browser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return rowMenu (row);
    if (e.x > list.getVisibleRowWidth() - 34)
        return host.plugin.library->toggleFavourite (entry (row).patch);
    choose (row);
}

/** Only when it tells one sound from another. */
int Browser::turnsShown (const Patch& p) const { return host.plugin.library->handsKnown (p.synth) ? host.plugin.library->toTurn (p) : 0; }

void Browser::hintRow (int row)
{
    const auto& p = entry (row).patch;
    const auto& library = *host.plugin.library;
    juce::StringArray turn;
    for (size_t h = 0; h < info (p.synth).hands.size(); ++h)
        if (library.handNow (p.synth, static_cast<int> (h)) != p.hand[h])
            turn.add (info (p.synth).hands[h].name);
    host.hint (entry (row).name(), ! library.handsKnown (p.synth) ? "Set the yellow controls on the synth once and press Done. Then each sound shows how many of them it needs different."
                                   : turn.isEmpty() ? juce::String ("Nothing to set on the synth itself.")
                                                    : juce::String (turn.size()) + " to set on the synth itself: " + turn.joinIntoString (", ") + ".");
}

void Browser::rowMenu (int row)
{
    const auto e = entry (row);
    juce::PopupMenu m;
    m.addSectionHeader (e.name());
    if (const juce::String source (e.patch.source); source.startsWith ("https://"))
        m.addItem ("Open the page of " + e.maker(), [source] { juce::URL (source).launchInDefaultBrowser(); });
    m.addItem (host.plugin.library->isFavourite (e.patch) ? "Remove from favourites" : "Add to favourites", [this, e] { host.plugin.library->toggleFavourite (e.patch); });
    if (e.isUser())
    {
        m.addItem ("Edit", [this, e]
        {
            if (host.plugin.capture().name != e.patch.name)
                host.plugin.load (e.patch);
            host.editSound();
        });
        m.addItem ("Delete (to the Recycle Bin)", [this, e] { if (! host.plugin.library->remove (e)) host.hint ("Not deleted", "Windows did not let go of " + e.file.getFullPathName()); });
        m.addItem ("Show in folder", [e] { e.file.revealToUser(); });
    }
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition().withParentComponent (getTopLevelComponent()));
}

void Browser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool chosen)
{
    if (row >= getNumRows())
        return;
    const auto& e = entry (row);
    const auto& ink = host.ink();
    auto r = juce::Rectangle<int> (w, h).toFloat().withTrimmedBottom (3.0f).withTrimmedRight (6.0f);
    if (chosen)
    {
        g.setColour (theme::paper);
        g.fillRoundedRectangle (r, 4.0f);
    }
    drawPrint (g, r.removeFromLeft (56.0f).reduced (4.0f, 4.0f), e.patch, false, false);
    r.removeFromLeft (8.0f);

    drawStar (g, r.removeFromRight (30.0f).getCentre(), host.plugin.library->isFavourite (e.patch), chosen, ink);
    if (const int turns = turnsShown (e.patch); turns > 0)
        drawTurns (g, r.removeFromRight (24.0f).withSizeKeepingCentre (19.0f, 19.0f), turns, ink.deep);
    g.setColour (chosen ? ink.deep : theme::paper);
    g.setFont (theme::text (17.0f));
    g.drawText (e.name(), r.removeFromTop (r.getHeight() * 0.56f), juce::Justification::bottomLeft, true);
    g.setColour (chosen ? ink.deep : theme::paper.withAlpha (0.85f));
    g.setFont (theme::text (13.5f, theme::Weight::medium));
    const auto maker = e.maker();
    g.drawText (maker, r, juce::Justification::topLeft, true);
    r.removeFromLeft (juce::GlyphArrangement::getStringWidth (theme::text (13.5f, theme::Weight::medium), maker) + 10.0f);
    g.setColour (chosen ? ink.deep.withAlpha (0.75f) : ink.quiet);
    g.drawText (tagsOf (e.patch), r, juce::Justification::topLeft, true);
}

void Browser::paint (juce::Graphics& g)
{
    const auto& ink = host.ink();
    for (int i = 0; i < static_cast<int> (chips.size()); ++i)
    {
        const auto& chip = chips[static_cast<size_t> (i)];
        const auto r = chip.area.toFloat();
        const bool on = wanted.contains (chip.name), some = chip.count > 0;
        g.setColour (on ? theme::paper : i == over && some ? ink.plate.brighter (0.12f) : chip.special ? ink.deep : ink.plate);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? ink.deep : theme::paper.withAlpha (some ? 0.95f : 0.35f));
        g.setFont (theme::text (14.0f));
        g.drawText (chip.name, r, juce::Justification::centred, false);
    }
    if (found.empty())
    {
        g.setColour (ink.quiet);
        g.setFont (theme::text (15.0f, theme::Weight::medium));
        const auto why = wanted.contains (yours) ? "Press New, or change any sound, and Save. It appears here." : wanted.contains (foundOnline) && ! host.plugin.library->hasFound() ? "Run tools/found.py once to fetch the sounds other people share." : wanted.contains (favourites) ? "Click the star of a sound to keep it here."
                       : wanted.contains (handsOff) ? "No sound fits how the synth stands now. Set the yellow controls and press Done." : "No sound fits. Take a tag off, or search for something else.";
        g.drawFittedText (why, list.getBounds().withHeight (70).reduced (10, 6), juce::Justification::topLeft, 3);
    }
}

void Browser::mouseMove (const juce::MouseEvent& event)
{
    const auto e = event.getEventRelativeTo (this); // it also hears the rows of the list
    if (const int row = list.isVisible() && list.getBounds().contains (e.getPosition()) ? list.getRowContainingPosition (e.x - list.getX(), e.y - list.getY()) : -1; row != std::exchange (overRow, row) && row >= 0 && row < count())
        hintRow (row);
    if (overRow >= 0)
        return;
    int now = -1;
    for (int i = 0; i < static_cast<int> (chips.size()); ++i)
        if (chips[static_cast<size_t> (i)].area.contains (e.getPosition()))
            now = i;
    if (now == over)
        return;
    over = now;
    if (now < 0)
        host.hint ({}, {});
    else
    {
        const auto& chip = chips[static_cast<size_t> (now)];
        host.hint (chip.name, chip.name == handsOff ? juce::String (chip.count) + " sounds need nothing turned on the synth as it stands now."
                              : chip.name == own ? juce::String (chip.count) + " sounds made for this plugin."
                              : chip.name == foundOnline ? juce::String (chip.count) + " patches other people share. Right-click one for the page it comes from." : juce::String (chip.count) + " sounds. Choose more tags to narrow it down.");
    }
    repaint();
}

void Browser::mouseExit (const juce::MouseEvent&)
{
    over = overRow = -1;
    host.hint ({}, {});
    repaint();
}

void Browser::mouseDown (const juce::MouseEvent& event)
{
    const auto e = event.getEventRelativeTo (this);
    for (const auto& chip : chips)
        if (chip.area.contains (e.getPosition()))
            return toggleChip (juce::String (chip.name)); // a copy: filter() goes over the chips
}
