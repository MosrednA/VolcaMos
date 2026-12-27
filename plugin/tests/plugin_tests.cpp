#include "../ui/Editor.h"
#include "../ui/Print.h"

#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <mutex>
#include <thread>

using namespace volca;

namespace
{
constexpr int block = 256;

struct Head : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing);
        p.setBpm (120.0);
        return p;
    }
    bool playing = false;
};

/** The plugin on a track: runs blocks and keeps what comes out. */
struct Track
{
    Track()
    {
        plugin.setPlayHead (&head);
        plugin.setRateAndBufferSizeDetails (48000.0, block);
        plugin.prepareToPlay (48000.0, block);
    }

    void run (int blocks, juce::MidiBuffer in = {})
    {
        for (int i = 0; i < blocks; ++i)
        {
            juce::AudioBuffer<float> audio (2, block);
            for (int s = 0; s < block; ++s)
                audio.setSample (0, s, 0.5f), audio.setSample (1, s, -0.25f);
            juce::MidiBuffer midi;
            midi.swapWith (in);
            bypassed ? plugin.processBlockBypassed (audio, midi) : plugin.processBlock (audio, midi);
            audioKept = audioKept && juce::exactlyEqual (audio.getSample (0, 7), 0.5f) && juce::exactlyEqual (audio.getSample (1, block - 1), -0.25f);
            for (const auto m : midi)
                out.push_back (m.getMessage().withTimeStamp (static_cast<double> (time + m.samplePosition)));
            time += block;
        }
    }

    std::vector<juce::MidiMessage> take() { return std::exchange (out, {}); }
    VolcaMosProcessor plugin;
    Head head;
    std::vector<juce::MidiMessage> out;
    long long time = 0;
    bool audioKept = true, bypassed = false;
};

struct Counted { int ccs = 0, ons = 0, offs = 0, down = 0, otherChannel = 0; double lastCC = -1.0, firstNote = -1.0; };
Counted count (const std::vector<juce::MidiMessage>& list, int channel)
{
    Counted c;
    for (const auto& m : list)
    {
        c.otherChannel += m.getChannel() != channel;
        if (m.isController()) { ++c.ccs; c.lastCC = m.getTimeStamp(); }
        if (m.isNoteOn()) { ++c.ons; ++c.down; if (c.firstNote < 0.0) c.firstNote = m.getTimeStamp(); }
        if (m.isNoteOff()) { ++c.offs; --c.down; }
    }
    return c;
}

/** Chooses from the More menu; a grey item does nothing. */
void pick (Panel& panel, const char* start)
{
    const auto menu = panel.moreMenu();
    for (juce::PopupMenu::MenuItemIterator i (menu); i.next();)
        if (auto& item = i.getItem(); item.text.startsWith (start))
        {
            if (item.isEnabled && item.action)
                item.action();
            return;
        }
    FAIL (start);
}

const Patch& factory (Synth s, const char* name)
{
    for (const auto& p : factoryPatches())
        if (p.synth == s && p.name == name)
            return p;
    FAIL (name);
    std::abort();
}
} // namespace

TEST_CASE ("A new instance sends the whole sound once, then only what changes")
{
    Track t;
    t.run (20);
    auto c = count (t.take(), 2);
    CHECK (c.ccs == keys::count);
    CHECK (c.otherChannel == 0);
    CHECK (c.ons == 0);
    t.run (20);
    CHECK (t.take().empty());
    t.plugin.param (Synth::keys, keys::cutoff).set (11);
    t.plugin.param (Synth::bass, bass::decay).set (11); // not on this track
    t.run (20);
    const auto out = t.take();
    REQUIRE (out.size() == 1);
    CHECK (out[0].isControllerOfType (44));
    CHECK (out[0].getControllerValue() == 11);
    CHECK (t.audioKept);
}

TEST_CASE ("A CC from the track wins until the knob moves")
{
    Track t;
    t.run (20);
    t.take();
    juce::MidiBuffer in;
    in.addEvent (juce::MidiMessage::controllerEvent (2, 44, 12), 50);
    t.run (20, in);
    REQUIRE (count (t.take(), 2).ccs == 1); // passed on, not answered
    t.plugin.param (Synth::keys, keys::cutoff).set (73);
    t.run (20);
    CHECK (count (t.take(), 2).ccs == 1);
}

TEST_CASE ("Choosing a sound sends all of it and then plays it")
{
    for (const auto s : { Synth::keys, Synth::bass })
    {
        Track t;
        t.plugin.setSynth (s);
        t.run (20);
        t.take();
        for (const auto& p : factoryPatches())
        {
            if (p.synth != s)
                continue;
            INFO (p.name);
            t.plugin.load (p);
            t.run (1200);
            const auto c = count (t.take(), info (s).channel);
            CHECK (c.ccs == static_cast<int> (info (s).controls.size()));
            CHECK (c.otherChannel == 0);
            CHECK (c.ons > 0);
            CHECK (c.down == 0);
            CHECK (c.firstNote > c.lastCC);
            CHECK (c.firstNote - c.lastCC < 48000 * 0.03);
        }
        CHECK (t.audioKept);
    }
}

TEST_CASE ("While the song plays only its own notes are heard")
{
    Track t;
    t.plugin.play();
    t.run (30);
    t.head.playing = true;
    t.run (1);
    CHECK (count (t.take(), 2).down == 0); // the audition ended
    t.run (20);
    t.take();
    t.plugin.load (factory (Synth::keys, "Tin Harp"));
    juce::MidiBuffer in;
    in.addEvent (juce::MidiMessage::noteOn (2, 50, static_cast<juce::uint8> (77)), 100);
    t.run (400, in);
    auto out = t.take();
    CHECK (count (out, 2).ccs == keys::count);
    CHECK (count (out, 2).ons == 1);
    for (const auto& m : out)
        if (m.isController())
            CHECK (std::abs (std::fmod (m.getTimeStamp(), 400.0 * block) - 100.0) > 40.0);
    // Stopping does not bring the audition back; starting sends everything again.
    t.head.playing = false;
    t.run (50);
    CHECK (t.take().empty());
    t.head.playing = true;
    t.run (50);
    CHECK (count (t.take(), 2).ccs == keys::count);
}

TEST_CASE ("The user's own keys take over from the audition")
{
    Track t;
    t.plugin.setListen (Listen::loop);
    t.plugin.play();
    t.run (60);
    juce::MidiBuffer in;
    in.addEvent (juce::MidiMessage::noteOn (2, 50, static_cast<juce::uint8> (77)), 10);
    t.run (1, in);
    CHECK (count (t.take(), 2).down == 1);
    t.run (400);
    CHECK (t.take().empty());
}

TEST_CASE ("The Octave of the sound moves the song's notes and the audition")
{
    const auto pitches = [] (const std::vector<juce::MidiMessage>& list, bool on)
    {
        std::vector<int> out;
        for (const auto& m : list)
            if (on ? m.isNoteOn() : m.isNoteOff())
                out.push_back (m.getNoteNumber());
        return out;
    };
    const auto key = [] (int number, bool on)
    {
        juce::MidiBuffer in;
        in.addEvent (on ? juce::MidiMessage::noteOn (2, number, static_cast<juce::uint8> (77)) : juce::MidiMessage::noteOff (2, number), 30);
        return in;
    };
    using Pitches = std::vector<int>;
    Track t;
    t.head.playing = true;
    auto& octave = t.plugin.param (Synth::keys, keys::octave);
    t.run (20, key (57, true));
    auto out = t.take();
    CHECK (pitches (out, true) == Pitches { 57 }); // 8' is as written
    for (const auto& m : out)
        if (m.isNoteOn())
            CHECK (m.getVelocity() == 77);
    octave.set (0); // 32', while the note is down
    t.run (20, key (57, false));
    CHECK (pitches (t.take(), false) == Pitches { 57 });
    t.run (20, key (57, true));
    CHECK (pitches (t.take(), true) == Pitches { 33 });
    t.bypassed = true;
    t.run (2, key (57, false));
    CHECK (pitches (t.take(), false) == Pitches { 33 });
    t.run (2, key (57, true));
    t.run (2, key (57, false));
    out = t.take();
    CHECK (pitches (out, true) == Pitches { 57 });
    CHECK (pitches (out, false) == Pitches { 57 });
    t.bypassed = false;

    t.head.playing = false;
    t.run (20);
    t.take();
    t.plugin.play ("Chord");
    t.run (20);
    CHECK (pitches (t.take(), true) == Pitches { 33, 36, 40 });
    octave.set (3);
    t.plugin.stopListening();
    t.run (2);
    CHECK (pitches (t.take(), false) == Pitches { 33, 36, 40 });

    // Everything else passes as it came.
    juce::MidiBuffer in;
    const juce::uint8 sysex[] { 0xF0, 0x42, 0x01, 0xF7 };
    in.addEvent (sysex, 4, 5);
    in.addEvent (juce::MidiMessage::pitchWheel (2, 9000), 6);
    in.addEvent (juce::MidiMessage::programChange (2, 57), 7);
    t.run (1);
    t.take();
    t.run (1, in);
    out = t.take();
    REQUIRE (out.size() == 3);
    CHECK (out[0].isSysEx());
    CHECK (out[1].getPitchWheelValue() == 9000);
    CHECK (out[2].getProgramChangeNumber() == 57);
}

namespace
{
juce::MidiBuffer sceneAndNote (int number, int at, int key)
{
    juce::MidiBuffer in;
    in.addEvent (juce::MidiMessage::controllerEvent (1, sceneCC, number), at); // a clip can be on any channel
    in.addEvent (juce::MidiMessage::noteOn (2, key, static_cast<juce::uint8> (90)), at + 1);
    return in;
}

struct Told : juce::AudioProcessorParameter::Listener
{
    void parameterValueChanged (int index, float) override { ++times[index]; }
    void parameterGestureChanged (int, bool) override {}
    std::map<int, int> times;
};
} // namespace

TEST_CASE ("A clip chooses a scene: at once, whole, and in the right register")
{
    Track t;
    auto low = factory (Synth::keys, "Ghost Ferry"), high = factory (Synth::keys, "Coal Cart");
    low.value[keys::octave] = 0;
    high.value[keys::octave] = 3;
    t.plugin.setListen (Listen::off);
    t.plugin.load (low);
    t.plugin.keepScene (1);
    t.plugin.load (high);
    CHECK (t.plugin.scene() == 0);
    t.plugin.keepScene (2);
    CHECK (t.plugin.scene() == 2);
    t.plugin.param (Synth::keys, keys::expression).set (50);
    t.head.playing = true;
    t.run (30);
    t.take();

    Told told;
    for (auto* p : t.plugin.getParameters())
        p->addListener (&told);
    const auto began = static_cast<double> (t.time);
    t.run (1, sceneAndNote (1, 100, 60));
    t.run (30);
    auto out = t.take();
    CHECK (t.plugin.scene() == 1);
    std::map<int, int> last;
    int ccs = 0;
    for (const auto& m : out)
        if (m.isController())
        {
            ++ccs;
            last[m.getControllerNumber()] = m.getControllerValue();
            CHECK (m.getTimeStamp() >= began + 100.0);
            CHECK (m.getTimeStamp() < began + 100.0 + 0.036 * 48000.0);
        }
        else if (m.isNoteOn())
            CHECK (m.getNoteNumber() == 36); // 32' already
    CHECK (ccs == keys::count);
    CHECK_FALSE (last.contains (sceneCC));
    CHECK (last[11] == 50); // the level is not the scene's
    CHECK (last[44] == low.value[keys::cutoff]);
    int differ = 0;
    for (size_t i = 0; i < keys::count; ++i)
        differ += info (Synth::keys).controls[i].inPreset && low.value[i] != high.value[i];
    REQUIRE (differ > 3);
    for (const auto& m : std::vector (out.begin(), out.begin() + differ + 1)) // what differs is first; the note is among them
        if (m.isController())
            for (size_t i = 0; i < keys::count; ++i)
                if (info (Synth::keys).controls[i].cc == m.getControllerNumber())
                    CHECK (low.value[i] != high.value[i]);
    t.plugin.followScene();
    CHECK (t.plugin.capture().name == "Ghost Ferry");
    CHECK_FALSE (t.plugin.isEdited());
    CHECK (told.times.empty()); // Live would write it over the automation
    juce::MemoryBlock state;
    t.plugin.getStateInformation (state);
    t.plugin.load (high);
    CHECK_FALSE (told.times.empty()); // the user's own choice does go to the host
    told.times.clear();
    t.plugin.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (told.times.empty());
    CHECK (t.plugin.scene() == 1);
    for (auto* p : t.plugin.getParameters())
        p->removeListener (&told);

    // Round and round in a clip: nothing to do, and a knob that was turned stays.
    t.plugin.param (Synth::keys, keys::cutoff).set (99);
    t.run (30);
    t.take();
    t.run (5, sceneAndNote (1, 10, 60));
    CHECK (count (t.take(), 2).ccs == 0);
    CHECK (t.plugin.param (Synth::keys, keys::cutoff).get() == 99);

    // One that is empty is a controller like any other.
    t.run (5, sceneAndNote (9, 10, 60));
    CHECK (count (t.take(), 2).ccs == 1);
    CHECK (t.plugin.scene() == 1);
}

TEST_CASE ("CC 20 belongs to the volca drum and does not choose a scene")
{
    Track t;
    t.plugin.setListen (Listen::off);
    t.plugin.load (factory (Synth::keys, "Ghost Ferry"));
    t.plugin.keepScene (1);
    t.plugin.load (factory (Synth::keys, "Coal Cart"));
    t.run (30);
    t.take();
    juce::MidiBuffer in;
    in.addEvent (juce::MidiMessage::controllerEvent (1, 20, 1), 100);
    t.run (1, in);
    t.run (30);
    CHECK (t.plugin.scene() == 0);
    const auto out = t.take();
    REQUIRE (out.size() == 1);
    CHECK (out[0].isControllerOfType (20));
    CHECK (out[0].getControllerValue() == 1);
}

TEST_CASE ("The host chooses a scene with the parameter, and the project keeps them")
{
    Track t;
    t.plugin.setListen (Listen::off);
    t.plugin.load (factory (Synth::keys, "Ghost Ferry"));
    t.plugin.keepScene (1);
    t.plugin.load (factory (Synth::keys, "Coal Cart"));
    t.plugin.keepScene (16);
    t.plugin.setSynth (Synth::bass);
    CHECK_FALSE (t.plugin.sceneSound (1)); // each volca has its own
    t.plugin.load (factory (Synth::bass, "Fever"));
    t.plugin.keepScene (1);
    t.plugin.setSynth (Synth::keys);
    t.run (30);

    auto* scene = t.plugin.getParameters().getLast();
    CHECK (scene->getName (20) == "Scene");
    CHECK (scene->getText (1.0f, 10) == "16");
    CHECK (scene->getText (0.0f, 10) == "None");
    scene->setValue (1.0f / 16.0f);
    t.run (30);
    t.plugin.followScene();
    CHECK (t.plugin.capture().name == "Ghost Ferry");
    scene->setValue (5.0f / 16.0f); // empty: the sound stays
    t.run (5);
    t.plugin.followScene();
    CHECK (t.plugin.capture().name == "Ghost Ferry");
    scene->setValue (1.0f);
    t.run (30);
    t.plugin.followScene();
    CHECK (t.plugin.capture().name == "Coal Cart");

    juce::MemoryBlock state;
    t.plugin.getStateInformation (state);
    Track b;
    b.plugin.chooseScene (1); // nothing there yet
    b.plugin.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    b.run (30);
    b.plugin.followScene();
    CHECK (b.plugin.scene() == 16);
    CHECK (b.plugin.capture() == t.plugin.capture());
    CHECK (b.plugin.sceneSound (1) == t.plugin.sceneSound (1));
    CHECK (b.plugin.sceneSound (16) == t.plugin.sceneSound (16));
    CHECK_FALSE (b.plugin.sceneSound (2));

    // Another sound is not the scene any more, so the song can choose it again.
    b.plugin.load (factory (Synth::keys, "Ghost Ferry"));
    CHECK (b.plugin.scene() == 0);
    b.plugin.getParameters().getLast()->setValue (1.0f);
    b.run (1);
    b.plugin.followScene();
    CHECK (b.plugin.capture().name == "Coal Cart");
    b.plugin.chooseScene (1);
    CHECK (b.plugin.capture().name == "Ghost Ferry");
    b.plugin.undo();
    CHECK (b.plugin.capture().name == "Coal Cart");
    CHECK (b.plugin.scene() == 0);
    b.plugin.setSynth (Synth::bass);
    REQUIRE (b.plugin.sceneSound (1));
    CHECK (b.plugin.sceneSound (1)->name == "Fever");
    b.plugin.clearScene (1);
    CHECK_FALSE (b.plugin.sceneSound (1));

    // A project from before there were scenes has none.
    Track old;
    old.plugin.getStateInformation (state);
    t.plugin.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK_FALSE (t.plugin.sceneSound (1));
}

TEST_CASE ("The row of scenes keeps, chooses and empties")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    Editor editor (t.plugin);
    auto& row = editor.panel.scenes;
    const auto click = [&] (int number)
    {
        const auto at = row.cell (number).getCentre().toFloat();
        const auto now = juce::Time::getCurrentTime();
        row.mouseDown ({ juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &row, &row, now, at, now, 1, false });
    };
    const auto menu = [&] (int number, const char* start)
    {
        const auto m = row.menu (number);
        for (juce::PopupMenu::MenuItemIterator i (m); i.next();)
            if (i.getItem().text.startsWith (start) && i.getItem().isEnabled)
                return i.getItem().action(), true;
        return false;
    };
    t.plugin.load (factory (Synth::keys, "Ghost Ferry"));
    click (1);
    t.plugin.load (factory (Synth::keys, "Coal Cart"));
    click (16);
    click (1);
    CHECK (t.plugin.capture().name == "Ghost Ferry");
    CHECK (t.plugin.scene() == 1);
    t.plugin.param (Synth::keys, keys::cutoff).set (101);
    CHECK (t.plugin.isEdited());
    CHECK (menu (1, "Put"));
    CHECK_FALSE (t.plugin.isEdited());
    CHECK (t.plugin.sceneSound (1)->value[keys::cutoff] == 101);
    CHECK_FALSE (menu (2, "Empty"));
    CHECK (menu (16, "Empty"));
    CHECK_FALSE (t.plugin.sceneSound (16));
    CHECK (row.cell (16).getRight() <= row.getWidth());
    for (const auto& sound : { std::optional<Patch>(), std::optional (factory (Synth::keys, "Under the Ice")) })
        CHECK (juce::GlyphArrangement::getStringWidth (theme::text (14.5f), "Scene 16" + SceneRow::help (sound, 16)) + 14.0f < Panel::width - 48);
}

TEST_CASE ("What a control says about itself fits on the line")
{
    const auto width = [] (const juce::String& title, const juce::String& text)
    {
        return juce::GlyphArrangement::getStringWidth (theme::text (14.5f), title) + 14.0f + juce::GlyphArrangement::getStringWidth (theme::text (14.5f, theme::Weight::medium), text);
    };
    for (const auto s : { Synth::keys, Synth::bass })
        for (const auto& c : info (s).controls)
        {
            INFO (c.name << ": " << c.help);
            CHECK (width (c.name, c.help) < Panel::width - 48);
        }
    // What a sound says in the list, with everything still to be set by hand
    for (const auto s : { Synth::keys, Synth::bass })
    {
        juce::StringArray all;
        for (const auto& h : info (s).hands)
            all.add (h.name);
        CHECK (width ("A name that is quite long", "11 to set on the synth itself: " + all.joinIntoString (", ") + ".") < Panel::width - 48);
    }
}

TEST_CASE ("Looping goes on until it is stopped")
{
    Track t;
    t.plugin.setListen (Listen::loop);
    t.plugin.play();
    t.run (6000);
    CHECK (t.plugin.isHeard());
    t.plugin.stopListening();
    t.run (1);
    CHECK_FALSE (t.plugin.isHeard());
    const auto c = count (t.take(), 2);
    CHECK (c.ons > 12);
    CHECK (c.down == 0);
}

TEST_CASE ("Another synth, another channel or a bypass leaves no note behind")
{
    Track t;
    t.plugin.setListen (Listen::loop);
    t.plugin.play();
    t.run (40);
    CHECK (count (t.take(), 2).down == 3);
    t.plugin.setSynth (Synth::bass);
    t.run (1);
    auto out = t.take();
    CHECK (count (out, 2).offs == 3);
    for (const auto& m : out)
        if (m.isNoteOff())
            CHECK (m.getChannel() == 2);
    t.run (20);
    CHECK (count (out, 3).ccs + count (t.take(), 3).ccs == bass::count);

    t.plugin.play();
    t.run (30);
    CHECK (count (t.take(), 3).down == 1);
    t.plugin.setChannel (Synth::bass, 9);
    t.run (1);
    CHECK (count (t.take(), 3).offs == 1);
    t.plugin.play();
    t.run (30);
    t.take();
    t.bypassed = true;
    t.run (1);
    CHECK (count (t.take(), 9).offs == 1);
}

TEST_CASE ("Closing the window or removing the plugin ends the notes")
{
    // As in a DAW: the audio thread goes on while the window closes.
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    for (int round = 0; round < 12; ++round)
    {
        Track t;
        t.plugin.setListen (Listen::loop);
        std::atomic<bool> stop { false };
        std::atomic<int> blocks { 0 };
        std::thread audio ([&] { while (! stop) { t.run (1); ++blocks; std::this_thread::sleep_for (std::chrono::milliseconds (1)); } });
        {
            Editor editor (t.plugin);
            t.plugin.play();
            for (const int until = blocks + 8 + round; blocks < until;) // blocks and not time: Windows may let the thread sleep 16 ms
                juce::Thread::sleep (1);
        }
        const bool heard = t.plugin.isHeard();
        stop = true; // removed at once after the window
        audio.join();
        CHECK_FALSE (heard);
        const auto c = count (t.take(), 2);
        CHECK (c.ons > 0);
        CHECK (c.down == 0);
    }
}

TEST_CASE ("The project keeps both sounds and sends them again")
{
    Track a;
    a.plugin.load (factory (Synth::keys, "Ghost Ferry"));
    a.plugin.setSynth (Synth::bass);
    a.plugin.load (factory (Synth::bass, "Fever"));
    a.plugin.param (Synth::bass, bass::expression).set (70);
    a.plugin.param (Synth::bass, bass::slide).set (3);
    a.plugin.setHand (bass::peak, 13);
    a.plugin.setChannel (Synth::bass, 7);
    a.plugin.setListen (Listen::loop);
    juce::MemoryBlock state;
    a.plugin.getStateInformation (state);

    Track b;
    b.run (30);
    b.take();
    b.plugin.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (b.plugin.synth() == Synth::bass);
    CHECK (b.plugin.channel (Synth::bass) == 7);
    CHECK (b.plugin.listen() == Listen::loop);
    CHECK (b.plugin.capture() == a.plugin.capture());
    CHECK (b.plugin.param (Synth::bass, bass::expression).get() == 70);
    b.run (30);
    const auto c = count (b.take(), 7);
    CHECK (c.ccs == bass::count);
    CHECK (c.ons == 0); // opening a project makes no sound
    CHECK (c.otherChannel == 0);
    b.plugin.setSynth (Synth::keys);
    a.plugin.setSynth (Synth::keys);
    CHECK (b.plugin.capture() == a.plugin.capture());

    // The first test build kept four bytes; those and rubbish are passed over.
    const char old[] { 80, 0, 0, 0 };
    b.plugin.setStateInformation (old, 4);
    b.plugin.setStateInformation (nullptr, 0);
    CHECK (b.plugin.capture() == a.plugin.capture());
}

TEST_CASE ("The name of the track chooses the volca until the user does")
{
    Track t;
    juce::AudioProcessor::TrackProperties track;
    track.name = "Volca Bass";
    t.plugin.updateTrackProperties (track);
    CHECK (t.plugin.synth() == Synth::bass);
    track.name = "volca keys";
    t.plugin.updateTrackProperties (track);
    CHECK (t.plugin.synth() == Synth::keys);
    t.plugin.setSynth (Synth::bass);
    t.plugin.updateTrackProperties (track);
    CHECK (t.plugin.synth() == Synth::bass);
}

TEST_CASE ("Dice, knobs and presets can be taken back")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    const auto start = t.plugin.capture();
    t.plugin.param (Synth::keys, keys::expression).set (99);
    t.plugin.load (factory (Synth::keys, "Coal Cart"));
    CHECK (t.plugin.param (Synth::keys, keys::expression).get() == 99); // a sound does not touch the level
    CHECK_FALSE (t.plugin.isEdited());
    const auto coal = t.plugin.capture();
    t.plugin.roll();
    CHECK (t.plugin.capture().value != coal.value);
    CHECK (t.plugin.capture().hand == coal.hand); // hands not known: as the sound had them
    const auto rolled = t.plugin.capture();
    t.plugin.vary();
    CHECK (t.plugin.capture().value != rolled.value);
    CHECK (t.plugin.undo());
    CHECK (t.plugin.capture() == rolled);
    CHECK (t.plugin.undo());
    CHECK (t.plugin.capture() == coal);
    CHECK (t.plugin.undo());
    CHECK (t.plugin.capture().name == start.name);
    CHECK_FALSE (t.plugin.undo());
    CHECK (t.plugin.redo());
    CHECK (t.plugin.redo());
    CHECK (t.plugin.capture() == rolled);
    t.plugin.param (Synth::keys, keys::cutoff).set (120);
    CHECK (t.plugin.isEdited());
}

TEST_CASE ("The user's sounds, favourites and hands are kept on disk")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    auto& library = *t.plugin.library;
    library.refresh();
    const auto before = library.entries().size();
    t.plugin.setSynth (Synth::bass);
    t.plugin.load (factory (Synth::bass, "Mole"));
    CHECK (library.toTurn (t.plugin.capture()) == bass::handCount);
    for (int h = 0; h < bass::handCount; ++h)
        library.setHandNow (Synth::bass, h, t.plugin.capture().hand[static_cast<size_t> (h)]);
    CHECK (library.toTurn (t.plugin.capture()) == 0);
    CHECK (library.toTurn (factory (Synth::bass, "Fever")) > 0);

    t.plugin.setHand (bass::cutoff, 3);
    CHECK (t.plugin.saveAs ({ juce::CharPointer_UTF8 ("Mijn bas: \xc3\xa9\xc3\xa9n/twee"), "Mine", { "Bass", "Dark" }, "Slow" }).isEmpty());
    REQUIRE (library.entries().size() == before + 1);
    CHECK (library.exists (Synth::bass, juce::CharPointer_UTF8 ("Mijn bas: \xc3\xa9\xc3\xa9n/twee")));
    CHECK_FALSE (library.exists (Synth::keys, juce::CharPointer_UTF8 ("Mijn bas: \xc3\xa9\xc3\xa9n/twee")));
    const auto* saved = library.find (Synth::bass, juce::CharPointer_UTF8 ("Mijn bas: \xc3\xa9\xc3\xa9n/twee"));
    REQUIRE (saved != nullptr);
    CHECK (saved->isUser());
    CHECK (saved->patch == t.plugin.capture());
    library.toggleFavourite (saved->patch);

    Library again; // another start of the DAW
    CHECK (again.entries().size() == before + 1);
    CHECK (again.isFavourite (t.plugin.capture()));
    CHECK_FALSE (again.isFavourite (factory (Synth::bass, "Mole")));
    CHECK (again.handNow (Synth::bass, bass::peak) == factory (Synth::bass, "Mole").hand[bass::peak]);
    CHECK (again.handNow (Synth::keys, keys::peak) == -1);
}

TEST_CASE ("The user makes, edits, renames and deletes a sound")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    auto& library = *t.plugin.library;
    library.refresh();
    const auto before = library.entries().size();
    const auto files = [&] { return library.folder().findChildFiles (juce::File::findFiles, true, "*.volcamos").size(); };
    library.setHandNow (Synth::keys, keys::peak, 17);

    t.plugin.load (factory (Synth::keys, "Coal Cart"));
    CHECK (t.plugin.loadedFromUser() == nullptr);
    t.plugin.startNew();
    CHECK (t.plugin.capture().value[keys::cutoff] == Patch (Synth::keys).value[keys::cutoff]);
    CHECK (t.plugin.capture().hand[keys::peak] == 17);
    t.plugin.param (Synth::keys, keys::cutoff).set (33);
    REQUIRE (t.plugin.saveAs ({ " First ", "Listen", { "Pad", "Dark" }, "Two chords" }).isEmpty());
    REQUIRE (t.plugin.loadedFromUser() != nullptr);
    CHECK (t.plugin.loadedFromUser()->name() == "First");
    CHECK (t.plugin.loadedFromUser()->patch.value[keys::cutoff] == 33);
    CHECK (library.freeName (Synth::keys, "First") == "First 2");
    CHECK (library.freeName (Synth::keys, "Coal Cart") == "Coal Cart 2");
    CHECK (library.freeName (Synth::bass, "First") == "First");
    library.toggleFavourite (t.plugin.capture());

    // Edited in place, with a knob moved
    t.plugin.param (Synth::keys, keys::cutoff).set (44);
    CHECK (t.plugin.isEdited());
    REQUIRE (t.plugin.saveOver (*t.plugin.loadedFromUser(), { "First", "Again", { "Pad", "Warm" }, "Stabs" }).isEmpty());
    CHECK_FALSE (t.plugin.isEdited());
    CHECK (files() == 1);
    CHECK (library.find (Synth::keys, "First")->patch.note == "Again");
    CHECK (library.find (Synth::keys, "First")->patch.play == "Stabs");
    CHECK (library.find (Synth::keys, "First")->patch.value[keys::cutoff] == 44);

    // Another name, then only other capitals: the same file on Windows
    for (const char* name : { "Second", "SECOND" })
    {
        REQUIRE (t.plugin.saveOver (*t.plugin.loadedFromUser(), { name, {}, { "Pad", "Warm" }, "Stabs" }).isEmpty());
        CHECK (files() == 1);
        CHECK (library.find (Synth::keys, "First") == nullptr);
        REQUIRE (t.plugin.loadedFromUser() != nullptr);
        CHECK (t.plugin.loadedFromUser()->name() == name);
        CHECK (library.isFavourite (t.plugin.capture()));
    }

    // Deleted: the sound itself stays loaded
    const auto sound = t.plugin.capture();
    CHECK (library.remove (Library::Entry (*t.plugin.loadedFromUser())));
    CHECK (files() == 0);
    CHECK (library.entries().size() == before);
    CHECK (t.plugin.loadedFromUser() == nullptr);
    CHECK_FALSE (library.isFavourite (sound));
    CHECK (t.plugin.capture() == sound);
    CHECK_FALSE (library.remove (Library::Entry (*library.find (Synth::keys, "Coal Cart"))));
}

TEST_CASE ("The save sheet saves, renames, copies and replaces, and leaves other people's names alone")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    Editor editor (t.plugin);
    auto& sheet = editor.panel.sheet;
    auto& library = *t.plugin.library;
    const auto child = [&] (const juce::String& title) -> juce::Component*
    {
        for (auto* c : sheet.getChildren())
            if (c->getTitle() == title)
                return c;
        return nullptr;
    };
    auto* name = dynamic_cast<juce::TextEditor*> (child ("Name of the sound"));
    auto* copy = dynamic_cast<Button*> (child ("Save as new"));
    REQUIRE (name != nullptr);
    REQUIRE (copy != nullptr);
    const auto enter = [&] (const char* text) { sheet.open(); name->setText (text, false); name->onReturnKey(); };
    const auto mine = [&]
    {
        juce::StringArray names;
        for (const auto& e : library.entries())
            if (e.isUser())
                names.add (e.name());
        return names.joinIntoString (",");
    };
    t.plugin.load (factory (Synth::keys, "Coal Cart"));
    sheet.open();
    CHECK (name->getText() == "Coal Cart 2");
    enter ("Coal Cart"); // VolcaMos's own
    CHECK (sheet.isVisible());
    CHECK (mine().isEmpty());
    enter ("One");
    CHECK_FALSE (sheet.isVisible());
    CHECK (mine() == "One");
    enter ("Two");
    CHECK (mine() == "Two");
    sheet.open();
    name->setText ("Three", false);
    copy->onClick();
    CHECK (mine() == "Three,Two");
    CHECK (t.plugin.capture().name == "Three");
    t.plugin.param (Synth::keys, keys::cutoff).set (5);
    enter ("Two"); // replaces that one, this one stays as it was
    CHECK (mine() == "Three,Two");
    CHECK (library.find (Synth::keys, "Two")->patch.value[keys::cutoff] == 5);
    CHECK (library.find (Synth::keys, "Three")->patch.value[keys::cutoff] != 5);

    // Delete is in the More menu
    pick (editor.panel, "Delete");
    CHECK (mine() == "Three");
    editor.panel.refresh();
    pick (editor.panel, "Delete"); // the sound is still loaded, but no longer the user's: nothing happens
    CHECK (mine() == "Three");
}

TEST_CASE ("Nothing in the window covers another, and the list and tags open as they were left")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    {
        Editor editor (t.plugin);
        auto& panel = editor.panel;
        CHECK (panel.browser.isVisible()); // the first time: the list open, its tags folded
        CHECK_FALSE (panel.browser.tagsShown());
        for (const auto& [s, list] : { std::pair (Synth::keys, true), std::pair (Synth::bass, true), std::pair (Synth::keys, false), std::pair (Synth::bass, false) })
        {
            t.plugin.setSynth (s);
            panel.showList (list);
            panel.refresh();
            std::vector<juce::Component*> shown;
            for (auto* c : panel.getChildren())
                if (c->isVisible())
                    shown.push_back (c);
            for (size_t i = 0; i < shown.size(); ++i)
                for (size_t j = 0; j < shown.size(); ++j)
                {
                    INFO (shown[i]->getTitle() << " and " << shown[j]->getTitle());
                    CHECK (panel.getLocalBounds().contains (shown[i]->getBounds()));
                    CHECK ((i == j || ! shown[i]->getBounds().intersects (shown[j]->getBounds())));
                }
        }
        CHECK_FALSE (panel.browser.tagsShown());
        CHECK (panel.keyPressed (juce::KeyPress ('t', 0, 't')));
        CHECK (panel.browser.tagsShown());
        CHECK (panel.listShown()); // the tags are in it
        CHECK (panel.browser.isVisible());
        CHECK (panel.keyPressed (juce::KeyPress ('l', 0, 'l')));
        CHECK_FALSE (panel.browser.isVisible());
        const auto now = t.plugin.capture().name;
        CHECK (panel.keyPressed (juce::KeyPress (juce::KeyPress::downKey))); // goes on without the list
        CHECK (t.plugin.capture().name != now);
    }
    CHECK (Library().tagsShown()); // from disk
    CHECK_FALSE (Library().listShown());
    Editor again (t.plugin);
    CHECK (again.panel.browser.tagsShown());
    CHECK_FALSE (again.panel.browser.isVisible());
}

TEST_CASE ("The list slides away and back while the window stays as large")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    Editor editor (t.plugin);
    auto& panel = editor.panel;
    const auto size = editor.getBounds().withZeroOrigin();
    editor.setTopLeftPosition (-6000, 0);
    editor.addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresKeyPresses);
    editor.setVisible (true);
    REQUIRE (panel.isShowing());
    const int open = panel.browser.getX();
    const auto slide = [&] (bool shown, int to)
    {
        int between = 0;
        panel.showList (shown);
        for (int i = 0; i < 300 && (panel.browser.getX() != to || panel.browser.isVisible() != shown); ++i)
        {
            juce::Thread::sleep (5);
            juce::Timer::callPendingTimersSynchronously();
            between += panel.browser.getX() < open && panel.browser.isVisible() ? 1 : 0;
        }
        CHECK (between > 2);
        CHECK (panel.browser.getX() == to);
        CHECK (panel.browser.isVisible() == shown);
        CHECK (editor.getBounds().withZeroOrigin() == size);
    };
    slide (false, open - 400);
    slide (true, open);
}

TEST_CASE ("A sound shows how much to set by hand once the plugin knows how the synth stands")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Library library;
    CHECK_FALSE (library.handsKnown (Synth::bass));
    library.setHandNow (Synth::bass, 0, factory (Synth::bass, "Tractor Beam").hand[0]);
    CHECK (library.handsKnown (Synth::bass));
    CHECK_FALSE (library.handsKnown (Synth::keys));
}

TEST_CASE ("The More menu does what it says")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    Editor editor (t.plugin);
    auto& panel = editor.panel;
    t.plugin.load (factory (Synth::keys, "Coal Cart"));
    pick (panel, "Add to favourites");
    CHECK (t.plugin.library->isFavourite (t.plugin.capture()));
    pick (panel, "Remove from favourites");
    CHECK_FALSE (t.plugin.library->isFavourite (t.plugin.capture()));
    pick (panel, "New");
    CHECK (t.plugin.capture().name != "Coal Cart");
    const auto fresh = t.plugin.capture().name;
    t.plugin.undo();
    CHECK (t.plugin.capture().name == "Coal Cart");
    pick (panel, "Redo");
    CHECK (t.plugin.capture().name == fresh);
}

TEST_CASE ("Every setting has a place in the picture")
{
    const auto draw = [] (const Patch& p)
    {
        juce::Image image (juce::Image::ARGB, 408, 214, true, juce::SoftwareImageType()); // the graphics card may differ by a pixel from time to time
        juce::Graphics g (image);
        drawPrint (g, image.getBounds().toFloat(), p, true, false);
        return image;
    };
    const auto changed = [] (const juce::Image& a, const juce::Image& b)
    {
        int count = 0;
        for (int y = 0; y < a.getHeight(); ++y)
            for (int x = 0; x < a.getWidth(); ++x)
                count += a.getPixelAt (x, y) != b.getPixelAt (x, y) ? 1 : 0;
        return count;
    };
    for (const auto synth : { Synth::keys, Synth::bass })
    {
        Patch p (synth); // with an LFO and echoes, or their settings have nothing to work on
        if (synth == Synth::keys)
        {
            p.value[keys::lfoPitch] = p.value[keys::lfoCutoff] = 50;
            p.value[keys::delayFeedback] = 70;
        }
        else
            p.value[bass::lfoInt] = 60;
        const auto before = draw (p);
        CHECK (changed (before, draw (p)) == 0);
        const auto& about = info (synth);
        for (size_t c = 0; c < about.controls.size(); ++c)
            if (about.controls[c].inPreset)
            {
                auto q = p;
                q.value[c] = p.value[c] > about.controls[c].last() / 2 ? 0 : about.controls[c].last();
                INFO (about.id << " " << about.controls[c].id);
                CHECK (changed (before, draw (q)) > 300);
            }
        for (size_t h = 0; h < about.hands.size(); ++h)
        {
            auto q = p;
            q.hand[h] = p.hand[h] > about.hands[h].last() / 2 ? 0 : about.hands[h].last();
            INFO (about.id << " " << about.hands[h].id);
            CHECK (changed (before, draw (q)) > 300);
        }
    }
}

TEST_CASE ("Letters do nothing while the save sheet is open, and another sound closes it")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    Editor editor (t.plugin);
    auto& panel = editor.panel;
    CHECK (panel.keyPressed (juce::KeyPress ('n', 0, 'n')));
    panel.refresh();
    CHECK (t.plugin.capture().name == "New sound");
    CHECK (panel.keyPressed (juce::KeyPress ('s', 0, 's')));
    CHECK (panel.sheet.isVisible());
    CHECK_FALSE (panel.keyPressed (juce::KeyPress ('r', 0, 'r')));
    CHECK (t.plugin.capture().name == "New sound");
    t.plugin.load (factory (Synth::keys, "Coal Cart"));
    panel.refresh();
    CHECK_FALSE (panel.sheet.isVisible());
}

TEST_CASE ("Sounds found online keep their maker and are not the user's to delete")
{
    const auto place = juce::File::createTempFile ("volcamos");
    Library::useRoot (place);
    auto p = factory (Synth::bass, "Mole");
    p.name = "Borrowed";
    p.maker = "Some One";
    p.source = "https://example.org/borrowed";
    const auto file = place.getChildFile ("Found/bass/001 Borrowed.volcamos");
    REQUIRE (file.create().wasOk());
    REQUIRE (file.replaceWithText (p.toText (false)));
    Track t;
    auto& library = *t.plugin.library;
    library.refresh();
    const auto* found = library.find (Synth::bass, "Borrowed");
    REQUIRE (found != nullptr);
    CHECK (found->origin == Library::Origin::found);
    CHECK (found->maker() == "Some One");
    CHECK_FALSE (library.remove (Library::Entry (*found)));
    CHECK (library.find (Synth::bass, "Mole")->maker() == "VolcaMos");
    t.plugin.setSynth (Synth::bass);
    t.plugin.load (Patch (found->patch));
    CHECK (t.plugin.saveAs ({ "Mine now", {}, { "Bass", "Dark" }, "Line" }).isEmpty());
    CHECK (library.find (Synth::bass, "Mine now")->isUser());
    CHECK (library.find (Synth::bass, "Mine now")->maker() == "Some One"); // credit stays

    Editor editor (t.plugin);
    editor.panel.browser.toggleChip ("Found online");
    CHECK (editor.panel.browser.count() == 1);
    editor.panel.browser.toggleChip ("Found online");
    editor.panel.browser.setSearch ("some one");
    CHECK (editor.panel.browser.count() == 2);
}

TEST_CASE ("The user makes, puts on, renames and deletes tags of their own, on any sound")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    Editor editor (t.plugin);
    auto& panel = editor.panel;
    auto& browser = panel.browser;
    auto& library = *t.plugin.library;
    const auto fieldOf = [] (juce::Component& parent)
    {
        for (auto* c : parent.getChildren())
            if (auto* f = dynamic_cast<TagField*> (c))
                return f;
        std::abort();
    };
    const auto type = [&] (juce::Component& parent, const char* text)
    {
        auto* f = fieldOf (parent);
        REQUIRE (f->isVisible());
        f->setText (juce::CharPointer_UTF8 (text), false);
        f->onReturnKey();
        panel.refresh();
        return ! f->isVisible(); // whether the name was taken
    };
    const auto mine = [&]
    {
        juce::StringArray names;
        for (const auto& tag : library.ownTags())
            names.add (tag.name + ":" + juce::String (tag.sounds.size()));
        return names.joinIntoString (",");
    };
    const auto choose = [&] (const juce::PopupMenu& menu, const juce::String& sub, const juce::String& start)
    {
        for (juce::PopupMenu::MenuItemIterator i (menu, true); i.next();)
            if (auto& item = i.getItem(); item.text.startsWith (start) && item.action)
            {
                item.action();
                panel.refresh();
                return;
            }
        FAIL (sub << " " << start);
    };
    const auto rowOf = [&] (const char* name) { browser.setSearch (name); REQUIRE (browser.count() == 1); return 0; };

    // From the browser; names that are taken are refused and can be typed again
    browser.newTag (std::nullopt);
    CHECK_FALSE (type (browser, "dark"));
    CHECK_FALSE (type (browser, "Favourites"));
    CHECK (type (browser, " Run "));
    CHECK (mine() == "Run:0");
    browser.newTag (std::nullopt);
    fieldOf (browser)->setText ("Not this", false);
    fieldOf (browser)->onEscapeKey();
    CHECK (mine() == "Run:0");

    // On a sound of the plugin itself
    const auto& coal = factory (Synth::keys, "Coal Cart");
    choose (browser.soundMenu (rowOf ("Coal Cart")), "Your tags", "Run");
    CHECK (mine() == "Run:1");
    choose (browser.soundMenu (0), "Your tags", "New tag");
    CHECK (type (browser, "Live \xc3\xa9\xc3\xa9n"));
    CHECK (library.ownTagsOf (coal).size() == 2);
    choose (browser.soundMenu (0), "Your tags", "Live");
    CHECK (library.ownTagsOf (coal) == juce::StringArray ("Run"));
    CHECK (library.tagsOf (coal).size() == static_cast<int> (coal.tags.size()) + 1);
    browser.setSearch ("run");
    CHECK (browser.count() >= 1);
    browser.setSearch ({});
    browser.toggleChip ("Run");
    CHECK (browser.count() == 1);

    // Another name: what was chosen stays chosen
    browser.renameTag ("Run");
    CHECK_FALSE (type (browser, "Bass"));
    CHECK (type (browser, "RUN"));
    browser.renameTag ("RUN");
    CHECK (type (browser, "Train"));
    CHECK (library.ownTagsOf (coal) == juce::StringArray ("Train"));
    CHECK (browser.count() == 1);

    // In the save sheet: the copy keeps it and gets a new one; it stays out of the file
    t.plugin.load (coal);
    t.plugin.vary();
    panel.sheet.open();
    for (auto* c : panel.sheet.getChildren())
        if (auto* name = dynamic_cast<juce::TextEditor*> (c); name != nullptr && name->getTitle() == "Name of the sound")
        {
            const auto add = [&] (const char* tag) // the last chip
            {
                const auto at = fieldOf (panel.sheet)->getBounds().getCentre().toFloat();
                const auto now = juce::Time::getCurrentTime();
                panel.sheet.mouseDown ({ juce::Desktop::getInstance().getMainMouseSource(), at, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &panel.sheet, &panel.sheet, now, at, now, 1, false });
                CHECK (type (panel.sheet, tag));
            };
            add ("Mine");
            browser.renameTag ("Mine"); // while the sheet is open
            CHECK (type (browser, "Ours"));
            name->setText ("Copy", false);
            name->onReturnKey();
            break;
        }
    const auto* copy = library.find (Synth::keys, "Copy");
    REQUIRE (copy != nullptr);
    CHECK (library.ownTagsOf (copy->patch) == juce::StringArray ("Ours", "Train"));
    CHECK (copy->patch.tags == coal.tags);

    // They follow the sound to another name, and are there after a restart of the DAW
    REQUIRE (t.plugin.saveOver (*t.plugin.loadedFromUser(), { "Other", {}, coal.tags, "Chord" }).isEmpty());
    CHECK (library.ownTagsOf (library.find (Synth::keys, "Other")->patch).size() == 2);
    CHECK (Library().ownTagsOf (library.find (Synth::keys, "Other")->patch).size() == 2);
    CHECK (Library().ownTags().size() == 3);
    REQUIRE (library.remove (Library::Entry (*library.find (Synth::keys, "Other"))));
    CHECK (mine() == juce::CharPointer_UTF8 ("Live \xc3\xa9\xc3\xa9n:0,Ours:0,Train:1"));

    // Delete: with sounds it asks first. A chosen tag that goes no longer narrows the list.
    panel.refresh();
    CHECK (browser.count() == 1);
    choose (browser.tagMenu ("Train"), "Delete", "Yes, take it off 1 sound");
    CHECK (browser.count() == 40);
    choose (browser.tagMenu ("Ours"), {}, "Delete");
    CHECK (library.ownTags().size() == 1);
    CHECK (library.ownTagsOf (coal).isEmpty());
}

TEST_CASE ("The save sheet has room for many tags")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    Editor editor (t.plugin);
    for (int n = 1; n <= 40; ++n)
    {
        auto name = "A tag of my own " + juce::String (n);
        REQUIRE (t.plugin.library->addTag (name).isEmpty());
    }
    editor.panel.refresh();
    editor.panel.sheet.open();
    CHECK (editor.panel.sheet.getHeight() > SaveSheet::lowest);
    CHECK (editor.panel.getLocalBounds().contains (editor.panel.sheet.getBounds()));
}

TEST_CASE ("The keys of the window")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    Editor editor (t.plugin);
    auto& panel = editor.panel;
    const auto press = [&] (juce::KeyPress k) { const bool used = panel.keyPressed (k); panel.refresh(); return used; };
    CHECK (press (juce::KeyPress (juce::KeyPress::downKey)));
    const auto first = t.plugin.capture().name;
    CHECK (first == factoryPatches()[40].name); // bass files come first, the keys start here
    press (juce::KeyPress (juce::KeyPress::downKey));
    CHECK (t.plugin.capture().name != first);
    press (juce::KeyPress (juce::KeyPress::upKey));
    CHECK (t.plugin.capture().name == first);
    CHECK (press (juce::KeyPress ('r', 0, 'r')));
    CHECK (t.plugin.capture().name != first);
    CHECK (press (juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)));
    CHECK (t.plugin.capture().name == first);
    CHECK_FALSE (press (juce::KeyPress (juce::KeyPress::spaceKey))); // the host's

    panel.browser.toggleChip ("Voice");
    panel.browser.toggleChip ("Drone");
    CHECK (panel.browser.count() == 2);
    t.plugin.setSynth (Synth::bass);
    panel.refresh();
    press (juce::KeyPress (juce::KeyPress::downKey));
    CHECK (t.plugin.capture().synth == Synth::bass);
}


TEST_CASE ("Zoom steps with the keys and from the menu, and is kept")
{
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    Track t;
    const auto ctrl = juce::ModifierKeys::commandModifier;
    {
        Editor editor (t.plugin);
        auto& panel = editor.panel;
        const auto percent = [&] { return juce::roundToInt (100.0 * editor.getWidth() / Panel::width); };
        CHECK (percent() == 100);
        for (const int p : { 110, 125, 150, 175, 200, 200 })
        {
            CHECK (panel.keyPressed (juce::KeyPress ('=', ctrl, 0)));
            CHECK (percent() == p);
        }
        CHECK (panel.keyPressed (juce::KeyPress ('0', ctrl, 0)));
        CHECK (editor.getBounds().withZeroOrigin() == juce::Rectangle<int> (Panel::width, Panel::height));
        for (const int p : { 90, 75, 60, 60 })
        {
            CHECK (panel.keyPressed (juce::KeyPress ('-', ctrl, 0)));
            CHECK (percent() == p);
        }
        editor.setSize (juce::roundToInt (Panel::width * 1.18), juce::roundToInt (Panel::height * 1.18)); // dragged, between two steps
        panel.keyPressed (juce::KeyPress ('+', ctrl, 0));
        CHECK (percent() == 125);
        CHECK_FALSE (panel.keyPressed (juce::KeyPress ('=', 0, '='))); // without Ctrl the host's
        panel.editSound();
        CHECK (panel.keyPressed (juce::KeyPress ('-', ctrl, 0)));
        CHECK (percent() == 110);
        CHECK (panel.sheet.isVisible());
    }
    Editor again (t.plugin);
    CHECK (std::abs (again.getWidth() - Panel::width * 1.1) <= 1.0);
}
int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    Library::useRoot (juce::File::createTempFile ("volcamos"));
    return Catch::Session().run (argc, argv);
}
