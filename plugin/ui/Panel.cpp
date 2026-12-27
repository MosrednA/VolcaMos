#include "../Platform.h"
#include "Panel.h"

#include "Print.h"

using namespace volca;

namespace
{
constexpr int margin = 24, listWidth = 372, faceX = margin + listWidth + 28;
static_assert (Face::narrow == Panel::width - margin - faceX && Face::wide == Panel::width - 2 * margin);
constexpr int top = 78, soundHeight = 214, sceneTop = top + soundHeight + 10, sceneHeight = 30, faceTop = sceneTop + sceneHeight + 10;
constexpr double slideTime = 220.0; // ms
const juce::Rectangle<int> keysTab { 206, 14, 164, 44 }, bassTab { 374, 14, 164, 44 };
} // namespace

//==============================================================================
SaveSheet::SaveSheet (Host& h)
    : host (h), keep (h, "Save", "Keeps this sound as a text file in Documents, VolcaMos, Presets.", Button::Kind::strong),
      copy (h, "Save as new", "Keeps the old one too."), cancel (h, "Cancel", "Back without saving."), field (h)
{
    const auto style = [this] (juce::TextEditor& t, float size, const juce::String& title)
    {
        t.setFont (theme::text (size));
        t.setIndents (12, 9);
        t.setTitle (title);
        t.onReturnKey = [this] { save (false); };
        t.onEscapeKey = [this] { close(); };
    };
    style (name, 20.0f, "Name of the sound");
    style (note, 15.5f, "Note");
    name.onTextChange = [this] { nameChanged(); };
    name.setInputRestrictions (60);
    note.setInputRestrictions (110);
    keep.onClick = [this] { save (false); };
    copy.onClick = [this] { save (true); };
    cancel.onClick = [this] { close(); };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &name, &note, &keep, &copy, &cancel })
        addAndMakeVisible (c);
    addChildComponent (field);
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
    auto from = p; // a varied sound keeps the tags of the one it came from
    from.name = now.trimCharactersAtEnd (" *").toStdString();
    ownTags = host.plugin.library->ownTagsOf (mine ? p : from);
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
    {
        host.plugin.library->setOwnTags (host.plugin.capture(), ownTags);
        close();
    }
    repaint();
}

bool SaveSheet::isOn (const Chip& chip) const
{
    return chip.kind == Kind::ownTag ? ownTags.contains (chip.tag) : std::find (tags.begin(), tags.end(), chip.tag.toStdString()) != tags.end();
}

void SaveSheet::newTag()
{
    field.open ({}, [this] (const juce::String& text)
    {
        auto tag = text;
        const auto refused = host.plugin.library->addTag (tag);
        if (refused.isEmpty())
            ownTags.addIfNotAlreadyThere (tag);
        return refused;
    },
    [this] (bool byKey)
    {
        showTags();
        if (byKey)
            name.grabKeyboardFocus();
    });
    showTags();
}

void SaveSheet::tagRenamed (const juce::String& from, const juce::String& to)
{
    if (const int at = ownTags.indexOf (from); at >= 0)
        ownTags.set (at, to);
}

void SaveSheet::placeChips()
{
    chips.clear();
    int x = 20, y = 224;
    const auto add = [&] (const juce::String& tag, Kind kind)
    {
        const int w = kind == Kind::newTag && field.isVisible() ? TagField::width : juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::text (15.0f), tag)) + 22;
        if (x + w > getWidth() - 20)
        {
            x = 20;
            y += 33;
        }
        chips.push_back ({ tag, { x, y, w, 28 }, kind });
        x += w + 6;
    };
    for (const auto& group : tagGroups())
        for (const auto* tag : group.tags)
            add (tag, Kind::tag);
    for (const auto& tag : host.plugin.library->ownTags())
        add (tag.name, Kind::ownTag);
    add ("+ Tag", Kind::newTag);
    field.setBounds (chips.back().area);
    setSize (getWidth(), juce::jmax (lowest, y + 28 + 46)); // room for what went wrong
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
            if (chip.kind == Kind::newTag)
                return newTag();
            if (chip.kind == Kind::ownTag)
                isOn (chip) ? ownTags.removeString (chip.tag) : (void) ownTags.add (chip.tag);
            else if (std::erase (tags, chip.tag.toStdString()) == 0)
                tags.push_back (chip.tag.toStdString());
            return repaint();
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
        const bool on = isOn (chip);
        g.setColour (on ? theme::paper : chip.kind == Kind::newTag ? ink.plate : ink.deep);
        g.fillRoundedRectangle (chip.area.toFloat(), 4.0f);
        if (chip.kind != Kind::tag)
        {
            g.setColour (ink.quiet.withAlpha (0.55f));
            g.drawRoundedRectangle (chip.area.toFloat().reduced (0.5f), 4.0f, 1.0f);
        }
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
    const auto stretched = [this] (int w) { return w * getWidth() / narrow; };
    const int dialWidth = stretched (synth == Synth::keys ? 140 : 100);
    const int switches = static_cast<int> (hands.size()) - dials;
    const int switchWidth = synth == Synth::keys ? stretched (130) : (strip.getWidth() - dials * dialWidth) / switches;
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

    constexpr int gap = 10;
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
            {
                k->setRoom (juce::jlimit (0.0f, 1.0f, static_cast<float> (getWidth() - narrow) / static_cast<float> (wide - narrow)));
                k->setBounds (inside.removeFromLeft (each).reduced (2, 0));
            }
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
    : Host (p), browser (*this), sheet (*this), scenes (*this), picture (std::make_unique<Picture> (*this)), arrow (*this),
      listen (*this, "Listen", "When the song stands still, a chosen sound plays a short pattern: never, once, or over and over while you turn knobs.", { "Off", "Once", "Loop" }),
      play (*this, "Play", "Plays the pattern again. Enter does the same.", Button::Kind::strong),
      channel (*this, "Ch", "The MIDI channel of this volca. Where REAPER sets the channel of the hardware output, that one counts."),
      send (*this, "Send all", "Sends every control again, for when a knob on the synth was turned by hand."),
      dice (*this, "Roll", "A new sound that needs nothing turned by hand. Key R.", Button::Kind::strong), variation (*this, "Vary", "The same sound, a few steps to the side. Key V."),
      undo (*this, "Undo", "Back to the sound before. " + platform::undoKey + "."), save (*this, "Save", "Name, note, pattern and tags of this sound, and keep it among yours. Key S."),
      more (*this, "More", "Redo, a new empty sound, favourite and delete."),
      shown (p.capture()), list (p.library->listShown())
{
    setLookAndFeel (&look);
    setOpaque (true);
    setWantsKeyboardFocus (true);
    listen.onChoose = [this] (int i) { plugin.setListen (static_cast<Listen> (i)); };
    arrow.onClick = [this] { showList (! list); };
    play.onClick = [this] { plugin.isHeard() ? plugin.stopListening() : plugin.play(); };
    channel.onClick = [this] { channelMenu(); };
    send.onClick = [this] { plugin.sendAll(); };
    dice.onClick = [this] { plugin.roll(); };
    variation.onClick = [this] { plugin.vary(); };
    undo.onClick = [this] { plugin.undo(); };
    save.onClick = [this] { editSound(); };
    more.onClick = [this] { moreMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (more).withParentComponent (getTopLevelComponent())); };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &browser, picture.get(), &scenes, &arrow, &listen, &play, &channel, &send, &dice, &variation, &undo, &save, &more })
        addAndMakeVisible (c);
    addChildComponent (sheet);
    browser.onTagRenamed = [this] (const juce::String& from, const juce::String& to) { sheet.tagRenamed (from, to); };
    setSize (width, height);
    showSynth();
    setFolded (list ? 0.0f : 1.0f);
    refresh();
}

Panel::~Panel() { setLookAndFeel (nullptr); }

void Panel::showList (bool b)
{
    if (b == list)
        return;
    list = b;
    plugin.library->setListShown (b);
    slideFrom = folded;
    slideStart = juce::Time::getMillisecondCounterHiRes();
    if (isShowing())
        startTimerHz (60);
    else
        setFolded (list ? 0.0f : 1.0f);
}

void Panel::timerCallback()
{
    const auto left = 1.0f - static_cast<float> (juce::jmin (1.0, (juce::Time::getMillisecondCounterHiRes() - slideStart) / slideTime));
    const float to = list ? 0.0f : 1.0f;
    if (left <= 0.0f)
        stopTimer();
    setFolded (left <= 0.0f ? to : to + (slideFrom - to) * left * left * left); // quick, and then it settles
}

void Panel::setFolded (float f)
{
    folded = f;
    browser.setVisible (folded < 1.0f); // hidden it does not keep the keyboard
    arrow.setOpen (list);
    resized();
    repaint();
}

int Panel::left() const { return between (faceX, margin); }

void Panel::showSynth()
{
    look.setInks (ink());
    sendLookAndFeelChange();
    sheet.setVisible (false);
    face = std::make_unique<Face> (*this);
    addAndMakeVisible (*face);
    resized();
    repaint();
}

void Panel::resized()
{
    const int pictureWidth = between (408, 660), button = between (56, 82);
    browser.setBounds (left() - faceX + margin, top, listWidth, height - top - 38);
    arrow.setBounds (between (404, 0), (top + height - 38) / 2 - 44, 16, 88); // against the edge of the window when the list is away
    picture->setBounds (width - margin - pictureWidth, top, pictureWidth, soundHeight);
    scenes.setBounds (left(), sceneTop, soundWidth(), sceneHeight);
    sheet.setBounds (left(), top, soundWidth(), SaveSheet::lowest);
    if (face != nullptr)
        face->setBounds (left(), faceTop, soundWidth(), height - faceTop - 38);
    send.setBounds (width - margin - 82, 20, 82, 32);
    channel.setBounds (width - margin - 82 - 64, 20, 58, 32);
    play.setBounds (width - margin - 82 - 64 - 82, 20, 64, 32);
    listen.setBounds (width - margin - 82 - 64 - 82 - 176, 20, 170, 32);
    int x = left();
    for (auto* b : { &dice, &variation, &undo, &save, &more })
    {
        b->setBounds (x, top + soundHeight - 34, button, 34);
        x += button + 4;
    }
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
        else if (sheet.isVisible())
            sheet.showTags();
        repaint();
    }
    undo.setEnabled (plugin.canUndo());
    play.setEnabled (! plugin.hostPlays());
    play.setLabel (plugin.isHeard() ? "Stop" : "Play");
    face->refresh();
    scenes.refresh();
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
    m.addItem ("Redo   (" + platform::redoKey + ")", plugin.canRedo(), false, [this] { plugin.redo(); });
    m.addItem ("New, empty sound   (N)", [this] { plugin.startNew(); });
    m.addItem (plugin.library->isFavourite (now) ? "Remove from favourites" : "Add to favourites", [this, now] { plugin.library->toggleFavourite (now); });
    m.addSeparator();
    const juce::String remove (platform::deleteToTrash);
    if (const auto* e = plugin.loadedFromUser(); e != nullptr)
        m.addItem (remove, [this, gone = *e] // the sound itself stays loaded and can be saved again
        {
            if (! plugin.library->remove (gone))
                hint ("Not deleted", platform::os + " did not let go of " + gone.file.getFullPathName());
        });
    else
        m.addItem (remove, false, false, nullptr);
    if (zoom && setZoom)
    {
        m.addSeparator();
        juce::PopupMenu sizes;
        const double current = zoom();
        sizes.addItem (juce::String ("Bigger   (") + platform::zoomKey + "++)", [this] { zoomBy (1); });
        sizes.addItem (juce::String ("Smaller   (") + platform::zoomKey + "+-)", [this] { zoomBy (-1); });
        sizes.addSeparator();
        for (const double s : zoomSteps)
            sizes.addItem (juce::String (juce::roundToInt (s * 100)) + " %" + (s == 1.0 ? juce::String ("   (") + platform::zoomKey + "+0)" : juce::String()),
                           true, std::abs (s - current) < 0.01, [this, s] { setZoom (s); });
        m.addSubMenu ("Zoom   (" + juce::String (juce::roundToInt (current * 100)) + " %)", sizes);
    }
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
    juce::Rectangle<int> words (left(), top - 4, picture->getX() - 22 - left(), soundHeight - 40);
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
    const auto tags = plugin.library->tagsOf (shown);
    g.setColour (theme::paper.withAlpha (0.92f));
    g.setFont (theme::text (15.5f, theme::Weight::medium));
    if (! shown.note.empty())
        g.drawFittedText (juce::String::fromUTF8 (shown.note.c_str()), words.removeFromTop (40), juce::Justification::topLeft, 2, 1.0f);
    g.setFont (theme::text (14.0f));
    auto credits = words.removeFromTop (20);
    if (const auto* e = plugin.library->find (shown.synth, name); e != nullptr || ! shown.maker.empty()) // a varied sound still has its maker
    {
        const auto maker = "by " + (shown.maker.empty() ? e->isUser() ? juce::String ("you") : e->maker() : juce::String::fromUTF8 (shown.maker.c_str()));
        g.drawText (maker, credits, juce::Justification::topLeft, true);
        credits.removeFromLeft (juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::text (14.0f), maker)) + 12);
    }
    g.setColour (i.quiet);
    g.drawText (tags.joinIntoString ("  ") + (edited ? "   (changed)" : ""), credits, juce::Justification::topLeft, true);

    // The line at the bottom
    const juce::Rectangle<int> line (margin, height - 34, width - 2 * margin, 28);
    g.setFont (theme::text (14.5f));
    if (hintTitle.isEmpty())
    {
        g.setColour (i.quiet);
        g.drawText ("Up and down: next sound.   Enter: hear it again.   R: roll.   V: vary.   N: new.   S: save.   T: tags.   L: list.   " + platform::undoKey + ": undo.", line, juce::Justification::centredLeft, false);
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

void Panel::zoomBy (int steps)
{
    if (! zoom || ! setZoom)
        return;
    const double current = zoom();
    if (steps == 0)
        return setZoom (1.0);
    if (steps > 0)
    {
        for (const double s : zoomSteps)
            if (s > current + 0.01)
                return setZoom (s);
    }
    else
    {
        for (auto i = std::size (zoomSteps); i-- > 0;)
            if (zoomSteps[i] < current - 0.01)
                return setZoom (zoomSteps[i]);
    }
}

bool Panel::keyPressed (const juce::KeyPress& k)
{
    const auto letter = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
    if (k.getModifiers().isCommandDown()) // zoom, also with a sheet open
    {
        const int code = k.getKeyCode();
        if (code == '=' || code == '+') { zoomBy (1); return true; }
        if (code == '-' || code == '_') { zoomBy (-1); return true; }
        if (code == '0') { zoomBy (0); return true; }
    }
    if (sheet.isVisible()) // letters are for its fields
    {
        if (k == juce::KeyPress::escapeKey)
            sheet.close();
        return k == juce::KeyPress::escapeKey;
    }
    const bool plain = ! k.getModifiers().isAnyModifierKeyDown();
    if (k == juce::KeyPress::downKey) browser.step (1);
    else if (k == juce::KeyPress::upKey) browser.step (-1);
    else if (k == juce::KeyPress::returnKey) plugin.play();
    else if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) plugin.undo();
    else if (k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)
             || k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) plugin.redo();
    else if (plain && letter == 'r') plugin.roll();
    else if (plain && letter == 'v') plugin.vary();
    else if (plain && letter == 'n') plugin.startNew();
    else if (plain && letter == 's') editSound();
    else if (plain && letter == 'l') showList (! list);
    else if (plain && letter == 't')
    {
        browser.showTags (! list || ! browser.tagsShown()); // without the list: bring both
        showList (true);
    }
    else return false; // the rest is the host's: space plays the song
    return true;
}
