#include "Panel.h"

#include "Print.h"

using namespace volca;

namespace
{
constexpr int margin = 24, listWidth = 372, gap = 10;
constexpr int top = 78, bottom = Panel::height - 38, fullPicture = 408, fullHeight = 214;
const juce::Rectangle<int> keysTab { 206, 14, 140, 44 }, bassTab { 350, 14, 140, 44 };
} // namespace

//==============================================================================
SaveSheet::SaveSheet (Host& h)
    : host (h), keep (h, "Save", "Keeps this sound as a text file in Documents, VolcaMos, Presets.", Button::Kind::strong),
      copy (h, "Save as new", "Keeps the old one too."), cancel (h, "Cancel", "Back without saving.")
{
    const auto field = [this] (juce::TextEditor& t, float size, const juce::String& title)
    {
        t.setFont (theme::text (size));
        t.setIndents (12, 9);
        t.setTitle (title);
        t.onReturnKey = [this] { save (false); };
        t.onEscapeKey = [this] { close(); };
    };
    field (name, 20.0f, "Name of the sound");
    field (note, 15.5f, "Note");
    name.onTextChange = [this] { nameChanged(); };
    name.setInputRestrictions (60);
    note.setInputRestrictions (110);
    keep.onClick = [this] { save (false); };
    copy.onClick = [this] { save (true); };
    cancel.onClick = [this] { close(); };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &name, &note, &keep, &copy, &cancel })
        addAndMakeVisible (c);
}

void SaveSheet::open()
{
    const auto p = host.plugin.capture();
    const auto* e = host.plugin.loadedFromUser();
    mine = e != nullptr ? std::optional (*e) : std::nullopt;
    opened = p.name;
    tags = p.tags;
    play = p.play;
    problem.clear();
    const auto now = juce::String::fromUTF8 (p.name.c_str());
    name.setText (mine ? now : host.plugin.library->freeName (p.synth, now.trimCharactersAtEnd (" *")), false);
    name.applyColourToAllText (theme::paper);
    note.setText (juce::String::fromUTF8 (p.note.c_str()), false);
    note.applyColourToAllText (theme::paper);
    note.setTextToShowWhenEmpty ("A line about what to listen for", host.ink().quiet);
    showPattern();
    nameChanged();
    resized();
    setVisible (true);
    toFront (true);
    name.grabKeyboardFocus();
    name.selectAll();
}

/** The row of patterns of this volca. */
void SaveSheet::showPattern()
{
    juce::StringArray names;
    patternNames.clear();
    for (const auto& p : patterns())
        if (p.synth == host.plugin.synth())
        {
            names.add (p.name);
            patternNames.push_back (p.name);
        }
    pattern = std::make_unique<Selector> (host, "Pattern", "What you hear when this sound is chosen and the song stands still.", names);
    const auto at = std::find (patternNames.begin(), patternNames.end(), play);
    pattern->set (at == patternNames.end() ? 0 : static_cast<int> (at - patternNames.begin()));
    pattern->onChoose = [this] (int i)
    {
        play = patternNames[static_cast<size_t> (i)];
        pattern->set (i);
        host.plugin.play (play);
    };
    addAndMakeVisible (*pattern);
}

void SaveSheet::close()
{
    setVisible (false);
    if (auto* parent = getParentComponent())
        parent->grabKeyboardFocus();
}

/** The buttons say what will happen with this name. */
void SaveSheet::nameChanged()
{
    const auto text = name.getText().trim();
    const auto& library = *host.plugin.library;
    const auto* there = library.find (host.plugin.synth(), text);
    const bool same = mine && text == mine->name();
    const bool others = there != nullptr && ! there->isUser();
    const bool taken = ! same && library.exists (host.plugin.synth(), text) && ! (mine && text.equalsIgnoreCase (mine->name()));
    problem = others ? "A sound by " + there->maker() + " has this name. Choose another." : juce::String();
    keep.setEnabled (text.isNotEmpty() && ! others);
    keep.setLabel (taken ? "Replace" : mine && ! same ? "Rename" : "Save");
    copy.setVisible (mine && ! same && ! taken && ! others && text.isNotEmpty() && ! text.equalsIgnoreCase (mine->name()));
    repaint();
}

Label SaveSheet::label() const { return { name.getText(), note.getText(), tags, play }; }

void SaveSheet::save (bool asNew)
{
    nameChanged(); // Return can come before the field has said that it changed
    if (! keep.isEnabled())
        return;
    const auto text = name.getText().trim();
    // Another sound of the user has the name: that one is replaced and this one stays.
    const bool over = mine && ! asNew && (text.equalsIgnoreCase (mine->name()) || ! host.plugin.library->exists (host.plugin.synth(), text));
    problem = over ? host.plugin.saveOver (*mine, label()) : host.plugin.saveAs (label());
    if (problem.isEmpty())
        close();
    repaint();
}

void SaveSheet::placeChips()
{
    chips.clear();
    int x = 20, y = 224;
    for (const auto& group : tagGroups())
        for (const auto* tag : group.tags)
        {
            const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::text (15.0f), tag)) + 22;
            if (x + w > getWidth() - 20)
            {
                x = 20;
                y += 33;
            }
            chips.push_back ({ tag, { x, y, w, 28 } });
            x += w + 6;
        }
}

void SaveSheet::resized()
{
    name.setBounds (20, 44, getWidth() - 40 - 200, 42);
    keep.setBounds (getWidth() - 208, 44, 96, 42);
    cancel.setBounds (getWidth() - 106, 44, 86, 42);
    note.setBounds (20, 94, getWidth() - 40 - 200, 38);
    copy.setBounds (getWidth() - 208, 94, 188, 38);
    if (pattern != nullptr)
        pattern->setBounds (20, 164, getWidth() - 40, 34);
    placeChips();
}

void SaveSheet::mouseDown (const juce::MouseEvent& e)
{
    for (const auto& chip : chips)
        if (chip.area.contains (e.getPosition()))
        {
            if (std::erase (tags, chip.tag) == 0)
                tags.push_back (chip.tag);
            repaint();
        }
}

void SaveSheet::paint (juce::Graphics& g)
{
    const auto& ink = host.ink();
    g.setColour (ink.plate);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (theme::paper);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 6.0f, 2.0f);
    g.setFont (theme::text (16.0f));
    g.drawText (mine ? "Edit " + mine->name() : juce::String ("Save this sound"), 20, 12, getWidth() - 40, 26, juce::Justification::centredLeft, true);
    g.setColour (ink.quiet);
    g.setFont (theme::text (14.0f));
    g.drawText ("Pattern", 22, 141, 200, 20, juce::Justification::centredLeft);
    g.drawText ("Tags", 22, 201, 200, 20, juce::Justification::centredLeft);
    if (problem.isNotEmpty())
    {
        g.setColour (theme::hand);
        g.setFont (theme::text (14.0f, theme::Weight::medium));
        g.drawFittedText (problem, 20, getHeight() - 42, getWidth() - 40, 34, juce::Justification::centredLeft, 2);
    }
    g.setFont (theme::text (15.0f));
    for (const auto& chip : chips)
    {
        const bool on = std::find (tags.begin(), tags.end(), chip.tag) != tags.end();
        g.setColour (on ? theme::paper : ink.deep);
        g.fillRoundedRectangle (chip.area.toFloat(), 4.0f);
        g.setColour (on ? ink.deep : theme::paper);
        g.drawText (chip.tag, chip.area, juce::Justification::centred, false);
    }
}

//==============================================================================
Face::Face (Host& h)
    : host (h), synth (h.plugin.synth()),
      done (h, "Done", "Press this when the synth stands as the yellow controls say. The plugin cannot see it for itself.", Button::Kind::hand),
      tune (h, "Back in tune", "Puts the three oscillators in the middle of their pitch knobs.")
{
    const auto& i = info (synth);
    const auto knob = [this] (int control)
    {
        knobs.push_back (std::make_unique<Knob> (host, host.plugin.param (synth, control)));
        addAndMakeVisible (*knobs.back());
        return knobs.back().get();
    };
    const auto section = [&] (const char* title, std::initializer_list<int> controls)
    {
        Section s { title, {}, {} };
        for (const int c : controls)
            s.knobs.push_back (knob (c));
        return s;
    };
    if (synth == Synth::keys)
    {
        rows.push_back ({ { section ("VCO", { keys::detune, keys::portamento, keys::vcoEg }), section ("VCF", { keys::cutoff, keys::vcfEg }), section ("Level", { keys::expression }) } });
        rows.push_back ({ { section ("LFO", { keys::lfoRate, keys::lfoPitch, keys::lfoCutoff }), section ("EG", { keys::attack, keys::decay, keys::sustain }), section ("Delay", { keys::delayTime, keys::delayFeedback }) } });
    }
    else
    {
        rows.push_back ({ { section ("Pitch", { bass::pitch1, bass::pitch2, bass::pitch3 }), section ("LFO", { bass::lfoRate, bass::lfoInt }), section ("Level", { bass::expression }) } });
        rows.push_back ({ { section ("EG", { bass::attack, bass::decay, bass::cutoffEg }), section ("Notes", { bass::slide, bass::gate }) } });
        addAndMakeVisible (tune);
        tune.onClick = [this]
        {
            host.plugin.remember();
            for (const int c : { bass::pitch1, bass::pitch2, bass::pitch3 })
                host.plugin.param (synth, c).set (bass::inTune);
        };
    }
    for (int c = 0; c < static_cast<int> (i.controls.size()); ++c)
        if (const auto& control = i.controls[static_cast<size_t> (c)]; ! control.choices.empty())
        {
            juce::StringArray names;
            for (const auto& choice : control.choices)
                names.add (choice.name);
            auto& p = host.plugin.param (synth, c);
            auto s = std::make_unique<Selector> (host, control.name, control.help, names);
            s->onChoose = [this, &p] (int v)
            {
                host.plugin.remember();
                p.beginChangeGesture();
                p.set (v);
                p.endChangeGesture();
            };
            addAndMakeVisible (*s);
            selectors.push_back ({ std::move (s), &p });
        }
    for (int c = 0; c < static_cast<int> (i.hands.size()); ++c)
    {
        hands.push_back (std::make_unique<HandControl> (host, c));
        addAndMakeVisible (*hands.back());
    }
    addAndMakeVisible (done);
    done.onClick = [this]
    {
        const auto p = host.plugin.capture();
        for (int c = 0; c < static_cast<int> (hands.size()); ++c)
            host.plugin.library->setHandNow (synth, c, p.hand[static_cast<size_t> (c)]);
    };
    refresh();
}

void Face::showKnobs (bool b)
{
    knobsShown = b;
    for (auto& k : knobs)
        k->setVisible (b);
    for (auto& s : selectors)
        s.selector->setVisible (b);
    tune.setVisible (b);
}

void Face::refresh()
{
    for (auto& k : knobs)
        k->refresh();
    for (auto& s : selectors)
        s.selector->set (s.parameter->get());
    for (auto& c : hands)
        c->refresh();
    if (const int now = host.plugin.library->toTurn (host.plugin.capture()); now != turns)
    {
        turns = now;
        done.setVisible (turns > 0);
        repaint();
    }
}

void Face::resized()
{
    // By hand, across the top
    auto r = getLocalBounds();
    auto strip = r.removeFromTop (stripHeight).reduced (12, 0);
    strip.removeFromTop (29);
    strip.removeFromBottom (6);
    done.setBounds (getWidth() - 12 - 72, 4, 72, 22);
    int dials = 0;
    for (const auto& h : info (synth).hands)
        dials += h.choices.empty() ? 1 : 0;
    const int dialWidth = synth == Synth::keys ? 140 : 100;
    const int switches = static_cast<int> (hands.size()) - dials;
    const int switchWidth = synth == Synth::keys ? 130 : (strip.getWidth() - dials * dialWidth) / switches;
    for (size_t h = 0; h < hands.size(); ++h)
        hands[h]->setBounds (strip.removeFromLeft (info (synth).hands[h].choices.empty() ? dialWidth : switchWidth).withTrimmedRight (5));

    r.removeFromTop (10);
    auto choices = r.removeFromTop (54);
    choices.removeFromTop (20);
    if (synth == Synth::keys)
    {
        selectors[0].selector->setBounds (choices.removeFromLeft (choices.getWidth() * 60 / 100).withTrimmedRight (10));
        selectors[1].selector->setBounds (choices);
    }
    else
    {
        selectors[0].selector->setBounds (choices.removeFromLeft (choices.getWidth() * 60 / 100).withTrimmedRight (10));
        tune.setBounds (choices.removeFromLeft (130));
    }

    const int rowHeight = (r.getHeight() - gap * static_cast<int> (rows.size())) / static_cast<int> (rows.size());
    for (auto& row : rows)
    {
        r.removeFromTop (gap);
        auto line = r.removeFromTop (rowHeight);
        int cells = 0;
        for (const auto& s : row.sections)
            cells += static_cast<int> (s.knobs.size());
        const int cell = (line.getWidth() - gap * (static_cast<int> (row.sections.size()) - 1)) / cells;
        for (auto& s : row.sections)
        {
            s.area = &s == &row.sections.back() ? line : line.removeFromLeft (cell * static_cast<int> (s.knobs.size()));
            line.removeFromLeft (gap);
            auto inside = s.area.withTrimmedTop (22).withTrimmedBottom (4);
            const int each = inside.getWidth() / static_cast<int> (s.knobs.size());
            for (auto* k : s.knobs)
                k->setBounds (inside.removeFromLeft (each).reduced (2, 0));
        }
    }
}

void Face::paint (juce::Graphics& g)
{
    const auto& ink = host.ink();
    const auto plate = [&] (juce::Rectangle<int> r)
    {
        g.setColour (ink.plate);
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
    };
    const auto title = [&] (const juce::String& s, juce::Rectangle<int> r, juce::Colour c)
    {
        g.setColour (c);
        g.setFont (theme::text (14.0f));
        g.drawText (s, r, juce::Justification::centredLeft, false);
    };
    plate (getLocalBounds().removeFromTop (stripHeight));
    title (turns > 0 ? "Set these on the synth itself, then press Done" : "The synth stands right for this sound", { 14, 4, 420, 22 }, turns > 0 ? theme::hand : ink.quiet);
    if (! knobsShown)
        return;
    for (const auto& s : selectors)
        title (s.parameter->info.name, s.selector->getBounds().translated (2, -21).withHeight (20), ink.quiet);
    for (const auto& row : rows)
        for (const auto& s : row.sections)
        {
            plate (s.area);
            title (s.title, s.area.withHeight (24).withTrimmedLeft (12).withTrimmedTop (3), ink.quiet);
        }
}

//==============================================================================
class Panel::Picture : public Hinted
{
public:
    explicit Picture (Host& h) : Hinted (h, "This sound", printLegend (Synth::keys)) {}
    void show (const Patch& p, bool isHeard)
    {
        if (p == patch && isHeard == heard)
            return;
        if (p.synth != patch.synth)
            hintText = printLegend (p.synth);
        patch = p;
        heard = isHeard;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        juce::Path frame;
        frame.addRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.reduceClipRegion (frame);
        drawPrint (g, getLocalBounds().toFloat(), patch, true, heard);
    }

private:
    Patch patch { Synth::keys };
    bool heard = false;
};

Panel::Panel (VolcaMosProcessor& p)
    : Host (p), browser (*this), sheet (*this), picture (std::make_unique<Picture> (*this)),
      views (*this, "What you see", "Browse has every sound with its picture, Tweak the knobs of one sound, Both a list and the knobs. Keys 1, 2 and 3.", { "Browse", "Tweak", "Both" }),
      listen (*this, "Listen", "When the song stands still, a chosen sound plays a short pattern: never, once, or over and over while you turn knobs.", { "Off", "Once", "Loop" }),
      play (*this, "Play", "Plays the pattern again. Enter does the same.", Button::Kind::strong),
      channel (*this, "Ch", "The MIDI channel of this volca. Where REAPER sets the channel of the hardware output, that one counts."),
      send (*this, "Send all", "Sends every control again, for when a knob on the synth was turned by hand."),
      previous (*this, "Previous", "The sound before this one in the list. Arrow up."), next (*this, "Next", "The next sound in the list. Arrow down."),
      dice (*this, "Roll", "A new sound that needs nothing turned by hand. Key R.", Button::Kind::strong), variation (*this, "Vary", "The same sound, a few steps to the side. Key V."),
      undo (*this, "Undo", "Back to the sound before. Ctrl+Z."), save (*this, "Save", "Name, note, pattern and tags of this sound, and keep it among yours. Key S."),
      more (*this, "More", "Redo, a new empty sound, favourite and delete."),
      view (p.library->view()), shown (p.capture())
{
    setLookAndFeel (&look);
    setOpaque (true);
    setWantsKeyboardFocus (true);
    views.onChoose = [this] (int i) { setView (static_cast<View> (i)); };
    listen.onChoose = [this] (int i) { plugin.setListen (static_cast<Listen> (i)); };
    play.onClick = [this] { plugin.isHeard() ? plugin.stopListening() : plugin.play(); };
    channel.onClick = [this] { channelMenu(); };
    send.onClick = [this] { plugin.sendAll(); };
    previous.onClick = [this] { browser.step (-1); };
    next.onClick = [this] { browser.step (1); };
    dice.onClick = [this] { plugin.roll(); };
    variation.onClick = [this] { plugin.vary(); };
    undo.onClick = [this] { plugin.undo(); };
    save.onClick = [this] { editSound(); };
    more.onClick = [this] { moreMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (more).withParentComponent (getTopLevelComponent())); };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &browser, picture.get(), &views, &listen, &play, &channel, &send, &previous, &next, &dice, &variation, &undo, &save, &more })
        addAndMakeVisible (c);
    addChildComponent (sheet);
    setSize (width, height);
    showSynth();
    refresh();
}

Panel::~Panel() { setLookAndFeel (nullptr); }

void Panel::showSynth()
{
    look.setInks (ink());
    sendLookAndFeelChange();
    sheet.setVisible (false);
    face = std::make_unique<Face> (*this);
    addAndMakeVisible (*face);
    resized();
}

void Panel::setView (View v)
{
    view = v;
    plugin.library->setView (v);
    resized();
}

void Panel::resized()
{
    if (face == nullptr)
        return;
    const bool list = view != View::tweak, knobs = view != View::browse;
    const int left = view == View::both ? margin + listWidth + 28 : margin, w = width - margin - left;
    views.set (static_cast<int> (view));
    browser.setVisible (list);
    browser.showGallery (! knobs);
    picture->setVisible (knobs);
    face->showKnobs (knobs);
    constexpr int buttonHeight = 34, buttonsWidth = 296;
    const int soundHeight = list ? fullHeight : 134, pictureWidth = fullPicture * soundHeight / fullHeight; // more room for the knobs
    int y = top + soundHeight - buttonHeight;
    if (knobs)
    {
        browser.setBounds (margin, top, listWidth, bottom - top);
        wordsArea = { left, top - 4, w - pictureWidth - 22, soundHeight - buttonHeight - 6 };
        picture->setBounds (width - margin - pictureWidth, top, pictureWidth, soundHeight);
        face->setBounds (left, top + soundHeight + gap, w, bottom - top - soundHeight - gap);
    }
    else
    {
        y = bottom - Face::stripHeight - gap - buttonHeight - 4;
        wordsArea = { left, y - 6, w - buttonsWidth - 20, 46 };
        browser.setBounds (left, top, w, y - 14 - top);
        face->setBounds (left, bottom - Face::stripHeight, w, Face::stripHeight);
    }
    sheet.setBounds (left, top, w, 372);
    int x = knobs ? left : left + w - buttonsWidth;
    for (auto* b : { &previous, &next })
    {
        b->setVisible (! list); // the list itself does this
        b->setBounds (x, y, 76, buttonHeight);
        x += list ? 0 : 80;
    }
    x += list ? 0 : 16;
    for (auto* b : { &dice, &variation, &undo, &save, &more })
    {
        b->setBounds (x, y, 56, buttonHeight);
        x += 60;
    }
    send.setBounds (width - margin - 82, 20, 82, 32);
    channel.setBounds (width - margin - 82 - 64, 20, 58, 32);
    play.setBounds (width - margin - 82 - 64 - 82, 20, 64, 32);
    listen.setBounds (width - margin - 82 - 64 - 82 - 176, 20, 170, 32);
    views.setBounds (508, 20, 176, 32);
    repaint();
}

void Panel::refresh()
{
    if (const int now = plugin.revision(), books = plugin.library->revision(); now != seenRevision || books != seenLibrary)
    {
        const bool other = plugin.synth() != shown.synth;
        seenRevision = now;
        seenLibrary = books;
        shown = plugin.capture();
        if (other)
            showSynth();
        browser.refresh();
        listen.set (static_cast<int> (plugin.listen()));
        channel.setLabel ("Ch " + juce::String (plugin.channel (plugin.synth())));
        if (sheet.isVisible() && sheet.soundName() != shown.name)
            sheet.close();
        repaint();
    }
    undo.setEnabled (plugin.canUndo());
    play.setEnabled (! plugin.hostPlays());
    play.setLabel (plugin.isHeard() ? "Stop" : "Play");
    face->refresh();
    picture->show (plugin.capture(), plugin.isHeard());
    if (const bool now = plugin.isEdited(); now != edited)
    {
        edited = now;
        repaint();
    }
    save.setLabel (plugin.loadedFromUser() != nullptr && ! edited ? "Edit" : "Save");
}

void Panel::hint (const juce::String& title, const juce::String& text)
{
    hintTitle = title;
    hintText = text;
    repaint (0, height - 38, width, 38);
}

juce::PopupMenu Panel::moreMenu()
{
    juce::PopupMenu m;
    const auto now = plugin.capture();
    m.addItem ("Redo   (Ctrl+Y)", plugin.canRedo(), false, [this] { plugin.redo(); });
    m.addItem ("New, empty sound   (N)", [this] { plugin.startNew(); });
    m.addItem (plugin.library->isFavourite (now) ? "Remove from favourites" : "Add to favourites", [this, now] { plugin.library->toggleFavourite (now); });
    m.addSeparator();
    const juce::String remove ("Delete (to the Recycle Bin)");
    if (const auto* e = plugin.loadedFromUser(); e != nullptr)
        m.addItem (remove, [this, gone = *e] // the sound itself stays loaded and can be saved again
        {
            if (! plugin.library->remove (gone))
                hint ("Not deleted", "Windows did not let go of " + gone.file.getFullPathName());
        });
    else
        m.addItem (remove, false, false, nullptr);
    m.setLookAndFeel (&look);
    return m;
}

void Panel::channelMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("MIDI channel of the " + juce::String (info (plugin.synth()).name));
    for (int c = 1; c <= 16; ++c)
        m.addItem (juce::String (c), true, c == plugin.channel (plugin.synth()), [this, c] { plugin.setChannel (plugin.synth(), c); });
    m.setLookAndFeel (&look);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (channel).withParentComponent (getTopLevelComponent()));
}

void Panel::paint (juce::Graphics& g)
{
    const auto& i = ink();
    g.fillAll (i.wall);
    g.setColour (theme::paper);
    g.setFont (theme::display (25.0f));
    g.drawText ("VolcaMos", margin, 14, 176, 44, juce::Justification::centredLeft, false);

    // The switch: each synth keeps its own ink, also when it is off.
    for (const auto s : { Synth::keys, Synth::bass })
    {
        const auto tab = (s == Synth::keys ? keysTab : bassTab).toFloat();
        const bool on = s == plugin.synth();
        g.setColour (on ? theme::paper : theme::inks (s).mountain);
        g.fillRoundedRectangle (tab, 5.0f);
        g.setColour (on ? theme::inks (s).mountain : theme::paper);
        g.setFont (theme::display (17.0f));
        g.drawText (info (s).name, tab, juce::Justification::centred, false);
    }
    g.setColour (i.quiet);
    g.setFont (theme::text (14.0f));
    g.drawText ("Listen", listen.getX() - 58, 20, 50, 32, juce::Justification::centredRight, false);

    // The sound
    const auto name = juce::String::fromUTF8 (shown.name.c_str());
    if (view == View::browse)
        paintLine (g, name);
    else
        paintWords (g, name);
    paintHint (g);
}

/** The sound in one line, under the gallery. */
void Panel::paintLine (juce::Graphics& g, const juce::String& name)
{
    auto r = wordsArea;
    auto first = r.removeFromTop (26);
    g.setColour (theme::paper);
    g.setFont (theme::display (20.0f));
    g.drawText (name, first, juce::Justification::centredLeft, true);
    first.removeFromLeft (juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::display (20.0f), name)) + 14);
    paintCredits (g, first.withTrimmedTop (3), name, juce::Justification::centredLeft);
    g.setColour (theme::paper.withAlpha (0.92f));
    g.setFont (theme::text (15.0f, theme::Weight::medium));
    g.drawText (juce::String::fromUTF8 (shown.note.c_str()), r, juce::Justification::centredLeft, true);
}

void Panel::paintWords (juce::Graphics& g, const juce::String& name)
{
    auto words = wordsArea;
    g.setColour (theme::paper);
    const float size = juce::GlyphArrangement::getStringWidth (theme::display (30.0f), name) > static_cast<float> (words.getWidth()) * 1.7f ? 24.0f : 30.0f;
    g.setFont (theme::display (size));
    juce::AttributedString text;
    text.setLineSpacing (-2.0f);
    text.append (name, theme::display (size), theme::paper);
    juce::TextLayout layout;
    layout.createLayout (text, static_cast<float> (words.getWidth()));
    layout.draw (g, words.toFloat());
    words.removeFromTop (juce::roundToInt (layout.getHeight()) + 6);
    g.setColour (theme::paper.withAlpha (0.92f));
    g.setFont (theme::text (15.5f, theme::Weight::medium));
    if (! shown.note.empty())
        g.drawFittedText (juce::String::fromUTF8 (shown.note.c_str()), words.removeFromTop (40), juce::Justification::topLeft, 2, 1.0f);
    paintCredits (g, words.removeFromTop (20), name, juce::Justification::topLeft);
}

/** Who made it, its tags, and whether it was changed. */
void Panel::paintCredits (juce::Graphics& g, juce::Rectangle<int> credits, const juce::String& name, juce::Justification where)
{
    juce::StringArray tags;
    for (const auto& t : shown.tags)
        tags.add (juce::String (t));
    g.setColour (theme::paper.withAlpha (0.92f));
    g.setFont (theme::text (14.0f));
    if (const auto* e = plugin.library->find (shown.synth, name); e != nullptr || ! shown.maker.empty()) // a varied sound still has its maker
    {
        const auto maker = "by " + (shown.maker.empty() ? e->isUser() ? juce::String ("you") : e->maker() : juce::String::fromUTF8 (shown.maker.c_str()));
        g.drawText (maker, credits, where, true);
        credits.removeFromLeft (juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::text (14.0f), maker)) + 12);
    }
    g.setColour (ink().quiet);
    g.drawText (tags.joinIntoString ("  ") + (edited ? "   (changed)" : ""), credits, where, true);
}

/** The line at the bottom. */
void Panel::paintHint (juce::Graphics& g)
{
    const auto& i = ink();
    const juce::Rectangle<int> line (margin, height - 34, width - 2 * margin, 28);
    g.setFont (theme::text (14.5f));
    if (hintTitle.isEmpty())
    {
        g.setColour (i.quiet);
        g.drawText (juce::String (view == View::browse ? "Arrows" : "Up and down") + ": next sound.   Enter: hear it again.   R: roll.   V: vary.   N: new.   S: save.   T: tags.   1, 2, 3: browse, tweak, both.   Ctrl+Z: undo.", line, juce::Justification::centredLeft, false);
        return;
    }
    g.setColour (theme::paper);
    g.drawText (hintTitle, line, juce::Justification::centredLeft, false);
    const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::text (14.5f), hintTitle)) + 14;
    g.setColour (i.quiet);
    g.setFont (theme::text (14.5f, theme::Weight::medium));
    g.drawText (hintText, line.withTrimmedLeft (w), juce::Justification::centredLeft, true);
}

void Panel::mouseDown (const juce::MouseEvent& e)
{
    if (keysTab.contains (e.getPosition()))
        plugin.setSynth (Synth::keys);
    else if (bassTab.contains (e.getPosition()))
        plugin.setSynth (Synth::bass);
}

void Panel::mouseMove (const juce::MouseEvent& e)
{
    if (keysTab.contains (e.getPosition()) || bassTab.contains (e.getPosition()))
        hint ("Which volca is on this track", "The plugin sends to one synth: the one this track's MIDI output goes to.");
    else if (hintTitle.isNotEmpty())
        hint ({}, {});
}

bool Panel::keyPressed (const juce::KeyPress& k)
{
    const auto letter = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
    if (sheet.isVisible()) // letters are for its fields
    {
        if (k == juce::KeyPress::escapeKey)
            sheet.close();
        return k == juce::KeyPress::escapeKey;
    }
    const bool plain = ! k.getModifiers().isAnyModifierKeyDown();
    if (k == juce::KeyPress::downKey) browser.stepRow (1);
    else if (k == juce::KeyPress::upKey) browser.stepRow (-1);
    else if (view == View::browse && k == juce::KeyPress::rightKey) browser.step (1);
    else if (view == View::browse && k == juce::KeyPress::leftKey) browser.step (-1);
    else if (k == juce::KeyPress::returnKey) plugin.play();
    else if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) plugin.undo();
    else if (k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)) plugin.redo();
    else if (plain && letter == 'r') plugin.roll();
    else if (plain && letter == 'v') plugin.vary();
    else if (plain && letter == 'n') plugin.startNew();
    else if (plain && letter == 's') editSound();
    else if (plain && letter == 't') browser.showTags (! browser.tagsShown());
    else if (plain && letter >= '1' && letter <= '3') setView (static_cast<View> (letter - '1'));
    else return false; // the rest is the host's: space plays the song
    return true;
}
