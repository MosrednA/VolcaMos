#include "../Platform.h"
#include "Browser.h"

#include "Print.h"

using namespace volca;

namespace
{
using namespace filters;
constexpr int chipHeight = 22, chipGap = 4;

constexpr float chipText = 13.0f;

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
} // namespace

TagField::TagField (Host& h) : host (h)
{
    setFont (theme::text (15.0f));
    setIndents (7, 2);
    setTitle ("Name of the tag");
    setInputRestrictions (Library::longestTag);
    onReturnKey = [this] { finish (true, true); };
    onEscapeKey = [this] { finish (false, true); };
    onFocusLost = [this] { finish (true, false); };
}

void TagField::open (const juce::String& text, std::function<juce::String (const juce::String&)> a, std::function<void (bool)> c)
{
    accept = std::move (a);
    closed = std::move (c);
    setText (text, false);
    applyColourToAllText (theme::paper);
    setTextToShowWhenEmpty ("Name of the tag", host.ink().quiet);
    setVisible (true);
    toFront (false);
    grabKeyboardFocus();
    selectAll();
}

void TagField::finish (bool keep, bool byKey)
{
    if (closed == nullptr) // hiding takes the focus away, which comes here again
        return;
    if (keep && getText().trim().isNotEmpty())
        if (const auto problem = accept (getText().trim()); problem.isNotEmpty())
        {
            host.hint ("Not this name", problem);
            if (byKey)
                return;
        }
    const auto done = std::exchange (closed, nullptr);
    setVisible (false);
    done (byKey);
}

Browser::Browser (Host& h)
    : host (h), list ("Sounds", this), tagsButton (h, "Tags", "Shows the tags, to narrow the list down to basses, dark sounds, echoes and so on. Key T."), open (h.plugin.library->tagsShown()), field (h)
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
    addChildComponent (field);
}

void Browser::resized()
{
    search.setBounds (0, 0, getWidth() - 72, 36);
    tagsButton.setBounds (getWidth() - 66, 0, 66, 36);
    placeChips();
}

void Browser::placeChips()
{
    chips.clear();
    over = -1;
    int x = 0, y = 44;
    const auto add = [&] (const juce::String& name, Kind kind)
    {
        const bool typing = editing && ((kind == Kind::ownTag && *editing == name) || (kind == Kind::newTag && editing->isEmpty()));
        const int w = typing ? TagField::width : juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::text (chipText), name)) + 12;
        if (x + w > getWidth())
        {
            x = 0;
            y += chipHeight + chipGap;
        }
        chips.push_back ({ name, { x, y, w, chipHeight }, kind });
        if (typing)
            field.setBounds (chips.back().area);
        x += w + chipGap;
    };
    for (const auto& name : { handsOff, favourites, own, foundOnline, yours })
        add (name, Kind::filter);
    if (open)
        x = getWidth(); // the tags start on a line of their own
    for (const auto& group : tagGroups())
        for (const auto* tag : group.tags)
            if (open || wanted.contains (tag))
                add (tag, Kind::tag);
    seenTags.clear();
    for (const auto& tag : host.plugin.library->ownTags())
    {
        seenTags.add (tag.name);
        if (open || wanted.contains (tag.name) || editing == tag.name)
            add (tag.name, Kind::ownTag);
    }
    if (open || editing == juce::String())
        add ("+ Tag", Kind::newTag);
    y += chipHeight + 8;
    list.setBounds (0, y, getWidth(), getHeight() - y);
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
    return host.plugin.library->tagsOf (e.patch).contains (chip);
}

bool Browser::matches (const Library::Entry& e, const juce::StringArray& words) const
{
    if (e.patch.synth != host.plugin.synth())
        return false;
    const auto text = e.name() + " " + e.maker() + " " + juce::String::fromUTF8 (e.patch.note.c_str()) + " " + host.plugin.library->tagsOf (e.patch).joinIntoString (" ");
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
    repaint();
}

void Browser::refresh()
{
    juce::StringArray now;
    for (const auto& tag : host.plugin.library->ownTags())
        now.add (tag.name);
    if (now != seenTags)
    {
        for (const auto& tag : seenTags)
            if (! now.contains (tag)) // also when another window did it
                wanted.removeString (tag);
        placeChips();
    }
    filter();
}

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

bool Browser::keyPressed (const juce::KeyPress& k, juce::Component*)
{
    if (k == juce::KeyPress::downKey || k == juce::KeyPress::upKey)
        step (k == juce::KeyPress::downKey ? 1 : -1);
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
        return show (soundMenu (row));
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

void Browser::openField (const juce::String& text, std::function<juce::String (const juce::String&)> accept)
{
    editing = text;
    placeChips();
    filter(); // counts for the new chips
    field.open (text, std::move (accept), [this] (bool byKey)
    {
        editing.reset();
        placeChips();
        filter();
        if (auto* parent = getParentComponent(); parent != nullptr && byKey)
            parent->grabKeyboardFocus();
    });
}

void Browser::newTag (std::optional<Patch> sound)
{
    openField ({}, [this, sound] (const juce::String& text)
    {
        auto& library = *host.plugin.library;
        auto name = text;
        const auto problem = library.addTag (name);
        if (problem.isEmpty() && sound)
        {
            auto names = library.ownTagsOf (*sound);
            names.addIfNotAlreadyThere (name);
            library.setOwnTags (*sound, names);
        }
        return problem;
    });
}

void Browser::renameTag (const juce::String& tag)
{
    openField (tag, [this, tag] (const juce::String& text)
    {
        const auto problem = host.plugin.library->renameTag (tag, text);
        if (problem.isEmpty())
        {
            if (const int at = wanted.indexOf (tag); at >= 0)
                wanted.set (at, text);
            if (onTagRenamed)
                onTagRenamed (tag, text);
        }
        return problem;
    });
}

juce::PopupMenu Browser::tagMenu (const juce::String& tag)
{
    int sounds = 0;
    for (const auto& t : host.plugin.library->ownTags())
        if (t.name == tag)
            sounds = t.sounds.size();
    const auto remove = [this, tag] { host.plugin.library->removeTag (tag); };
    juce::PopupMenu m;
    m.addSectionHeader (tag);
    m.addItem ("Rename", [this, tag] { renameTag (tag); });
    if (sounds == 0)
        m.addItem ("Delete", remove);
    else // there is no Recycle Bin or Trash for this
    {
        juce::PopupMenu sure;
        sure.addItem ("Yes, take it off " + juce::String (sounds) + (sounds == 1 ? " sound" : " sounds"), remove);
        m.addSubMenu ("Delete", sure);
    }
    return m;
}

void Browser::show (juce::PopupMenu m)
{
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition().withParentComponent (getTopLevelComponent()));
}

juce::PopupMenu Browser::soundMenu (int row)
{
    const auto e = entry (row);
    juce::PopupMenu m;
    m.addSectionHeader (e.name());
    if (const juce::String source (e.patch.source); source.startsWith ("https://"))
        m.addItem ("Open the page of " + e.maker(), [source] { juce::URL (source).launchInDefaultBrowser(); });
    m.addItem (host.plugin.library->isFavourite (e.patch) ? "Remove from favourites" : "Add to favourites", [this, e] { host.plugin.library->toggleFavourite (e.patch); });
    juce::PopupMenu tags;
    const auto has = host.plugin.library->ownTagsOf (e.patch);
    for (const auto& tag : host.plugin.library->ownTags())
        tags.addItem (tag.name, true, has.contains (tag.name), [this, e, name = tag.name]
        {
            auto names = host.plugin.library->ownTagsOf (e.patch);
            if (names.contains (name))
                names.removeString (name);
            else
                names.add (name);
            host.plugin.library->setOwnTags (e.patch, names);
        });
    tags.addSeparator();
    tags.addItem ("New tag", [this, e] { newTag (e.patch); });
    m.addSubMenu ("Your tags", tags);
    if (e.isUser())
    {
        m.addItem ("Edit", [this, e]
        {
            if (host.plugin.capture().name != e.patch.name)
                host.plugin.load (e.patch);
            host.editSound();
        });
        m.addItem (platform::deleteToTrash, [this, e] { if (! host.plugin.library->remove (e)) host.hint ("Not deleted", platform::os + " did not let go of " + e.file.getFullPathName()); });
        m.addItem ("Show in folder", [e] { e.file.revealToUser(); });
    }
    return m;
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
    g.drawText (host.plugin.library->tagsOf (e.patch).joinIntoString ("  "), r, juce::Justification::topLeft, true);
}

void Browser::paint (juce::Graphics& g)
{
    const auto& ink = host.ink();
    for (int i = 0; i < static_cast<int> (chips.size()); ++i)
    {
        const auto& chip = chips[static_cast<size_t> (i)];
        const auto r = chip.area.toFloat();
        const bool on = wanted.contains (chip.name), some = chip.count > 0 || chip.kind == Kind::newTag;
        g.setColour (on ? theme::paper : i == over && some ? ink.plate.brighter (0.12f) : chip.kind == Kind::filter ? ink.deep : chip.kind == Kind::newTag ? ink.wall : ink.plate);
        g.fillRoundedRectangle (r, 4.0f);
        if (chip.kind == Kind::ownTag || chip.kind == Kind::newTag)
        {
            g.setColour (ink.quiet.withAlpha (0.55f));
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        }
        g.setColour (on ? ink.deep : theme::paper.withAlpha (some ? 0.95f : 0.35f));
        g.setFont (theme::text (chipText));
        g.drawText (chip.name, r, juce::Justification::centred, false);
    }
    if (found.empty())
    {
        g.setColour (ink.quiet);
        g.setFont (theme::text (15.0f, theme::Weight::medium));
        const auto why = wanted.contains (yours) ? "Press New, or change any sound, and Save. It appears here." : wanted.contains (foundOnline) && ! host.plugin.library->hasFound() ? "Run tools/found.py once to fetch the sounds other people share." : wanted.contains (favourites) ? "Click the star of a sound to keep it here."
                       : wanted.contains (handsOff) ? "No sound fits how the synth stands now. Set the yellow controls and press Done."
                       : wanted.size() == 1 && seenTags.contains (wanted[0]) && search.isEmpty() ? "Right-click a sound and choose Your tags to put this one on it." : "No sound fits. Take a tag off, or search for something else.";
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
        host.hint (chip.kind == Kind::newTag ? juce::String ("New tag") : chip.name, about (chip));
    }
    repaint();
}

juce::String Browser::about (const Chip& chip) const
{
    const juce::String count (chip.count);
    if (chip.kind == Kind::newTag)
        return "A tag of your own, for any sound. Right-click a sound to put it on or take it off.";
    if (chip.kind == Kind::ownTag)
        return count + (chip.count == 1 ? " sound" : " sounds") + " with this tag of yours. Right-click it to rename or delete it.";
    if (chip.name == handsOff)
        return count + " sounds need nothing turned on the synth as it stands now.";
    if (chip.name == own)
        return count + " sounds made for this plugin.";
    if (chip.name == foundOnline)
        return count + " patches other people share. Right-click one for the page it comes from.";
    return count + " sounds. Choose more tags to narrow it down.";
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
        {
            if (chip.kind == Kind::newTag)
                return newTag (std::nullopt);
            if (chip.kind == Kind::ownTag && e.mods.isPopupMenu())
                return show (tagMenu (chip.name));
            return toggleChip (juce::String (chip.name)); // a copy: filter() goes over the chips
        }
}
