#include "core/Audition.h"
#include "core/Dice.h"
#include "core/NoteShift.h"
#include "core/Patch.h"
#include "core/Sender.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

namespace volca { extern const char* const factoryPresetTexts[]; }
using namespace volca;

namespace
{
constexpr double rate = 48000.0;
struct Sent { long long at; int cc, value; };

std::array<int, maxControls> allCCs (const Patch& p)
{
    std::array<int, maxControls> out {};
    for (size_t c = 0; c < info (p.synth).controls.size(); ++c)
        out[c] = info (p.synth).controls[c].toCC (p.value[c]);
    return out;
}
} // namespace

TEST_CASE ("The CC numbers are Korg's, each used once")
{
    const auto check = [] (Synth s, std::set<int> wanted)
    {
        std::set<int> found, ids;
        for (const auto& c : info (s).controls)
            CHECK (found.insert (c.cc).second);
        CHECK (found == wanted);
    };
    check (Synth::keys, { 5, 11, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53 });
    check (Synth::bass, { 5, 11, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49 });
    CHECK (info (Synth::keys).controls.size() == static_cast<size_t> (keys::count));
    CHECK (info (Synth::keys).hands.size() == static_cast<size_t> (keys::handCount));
    CHECK (info (Synth::bass).controls.size() == static_cast<size_t> (bass::count));
    CHECK (info (Synth::bass).hands.size() == static_cast<size_t> (bass::handCount));
    CHECK (info (Synth::keys).controls[keys::cutoff].cc == 44);
    CHECK (info (Synth::keys).controls[keys::delayFeedback].cc == 53);
    CHECK (info (Synth::bass).controls[bass::pitch3].cc == 45);
    CHECK (info (Synth::bass).controls[bass::gate].cc == 49);
}

TEST_CASE ("A selector covers every CC value once and sends the middle of its range")
{
    for (const auto s : { Synth::keys, Synth::bass })
        for (const auto& c : info (s).controls)
        {
            if (c.choices.empty())
                continue;
            int next = 0;
            for (int i = 0; i <= c.last(); ++i)
            {
                const auto& choice = c.choices[static_cast<size_t> (i)];
                CHECK (choice.low == next);
                CHECK (c.toCC (i) >= choice.low);
                CHECK (c.toCC (i) <= choice.high);
                next = choice.high + 1;
            }
            CHECK (next == 128);
        }
}

TEST_CASE ("A preset survives being written and read")
{
    std::mt19937 random (1);
    for (const auto s : { Synth::keys, Synth::bass })
        for (int i = 0; i < 200; ++i)
        {
            auto p = roll (s, Patch (s).hand, random);
            p.note = "A line, with a comma";
            p.maker = "Some One";
            p.source = "https://example.org/a?b=c";
            p.licence = "CC BY 4.0";
            p.values = "estimated";
            for (size_t h = 0; h < info (s).hands.size(); ++h)
                p.hand[h] = static_cast<int> (random() % static_cast<unsigned> (info (s).hands[h].last() + 1));
            const auto read = readPatch (p.toText (true));
            REQUIRE (read.patch);
            CHECK (*read.patch == p);
            CHECK (read.skipped.empty());
        }
}

TEST_CASE ("What is not a preset is refused with a reason")
{
    for (const auto* text : { "", "themos 1\n", "volcamos 1\nsynth organ\n", "volcamos 1\nsynth keys\ncutoff 128\n", "volcamos 1\nsynth keys\ncutoff loud\n", "volcamos 1\nsynth keys\nvoice Choir\n",
                              "volcamos 1\nsynth keys\nhand peak 6:00\n", "volcamos 1\nsynth keys\nhand peak 9:15\n", "volcamos 1\nsynth bass\nhand wave1\n" })
    {
        const auto read = readPatch (text);
        CHECK_FALSE (read.patch);
        CHECK_FALSE (read.problem.empty());
    }
    const auto later = readPatch ("volcamos 1\r\nsynth keys\r\nsparkle 3\r\ncutoff 12\r\n");
    REQUIRE (later.patch);
    CHECK (later.patch->value[keys::cutoff] == 12);
    CHECK (later.skipped == std::vector<std::string> { "sparkle 3" });
}

TEST_CASE ("A whole preset goes out once, at half the speed of the cable")
{
    for (const int block : { 16, 64, 512, 4096 })
    {
        const Patch p (Synth::keys);
        Sender sender;
        sender.prepare (rate);
        std::vector<Sent> sent;
        for (long long at = 0; at < 48000; at += block)
            sender.process (info (p.synth), allCCs (p), {}, 0, block, [&] (int i, int cc, int v) { CHECK (i < block); sent.push_back ({ at + i, cc, v }); });
        REQUIRE (sent.size() == static_cast<size_t> (keys::count));
        CHECK (sender.isIdle());
        for (size_t i = 1; i < sent.size(); ++i)
            CHECK (sent[i].at - sent[i - 1].at >= 95);
        CHECK (sent.back().at < static_cast<long long> (0.035 * rate));
    }
}

TEST_CASE ("Only what changed is sent")
{
    Patch p (Synth::keys);
    Sender sender;
    sender.prepare (rate);
    int count = 0, last = -1;
    const auto run = [&] { for (int i = 0; i < 100; ++i) sender.process (info (p.synth), allCCs (p), {}, 0, 64, [&] (int, int cc, int v) { ++count; last = cc * 1000 + v; }); };
    run();
    count = 0;
    run();
    CHECK (count == 0);
    p.value[keys::cutoff] = 99;
    run();
    CHECK (count == 1);
    CHECK (last == 44099);
}

TEST_CASE ("Another sound in the middle of the song: what differs goes first, and not too early")
{
    Patch p (Synth::keys);
    Sender sender;
    sender.prepare (rate);
    std::vector<Sent> sent;
    const auto run = [&] (int earliest) { sender.process (info (p.synth), allCCs (p), {}, earliest, 4800, [&] (int i, int cc, int v) { sent.push_back ({ i, cc, v }); }); };
    run (0);
    sent.clear();
    p.value[keys::cutoff] = 99;
    p.value[keys::delayTime] = 3;
    sender.repeat();
    run (1000);
    REQUIRE (sent.size() == static_cast<size_t> (keys::count)); // each once
    CHECK (sent[0].at == 1000);
    CHECK (std::set<int> { sent[0].cc, sent[1].cc } == std::set<int> { 44, 52 });
    std::set<int> all;
    for (const auto& s : sent)
        all.insert (s.cc);
    CHECK (all.size() == static_cast<size_t> (keys::count));
    CHECK (sender.isIdle());
}

TEST_CASE ("No CC goes out just before or on top of a note")
{
    std::mt19937 random (7);
    for (int round = 0; round < 50; ++round)
    {
        const Patch p (Synth::bass);
        Sender sender;
        sender.prepare (rate);
        std::vector<long long> notes;
        std::vector<Sent> sent;
        for (long long at = 0; at < 9600; at += 256)
        {
            std::vector<int> busy;
            for (int i = static_cast<int> (random() % 90); i < 256; i += 30 + static_cast<int> (random() % 200))
                busy.push_back (i);
            for (const int b : busy)
                notes.push_back (at + b);
            sender.process (info (p.synth), allCCs (p), busy, 0, 256, [&] (int i, int cc, int v) { sent.push_back ({ at + i, cc, v }); });
        }
        CHECK (sent.size() == static_cast<size_t> (bass::count));
        for (const auto& s : sent)
            for (const auto n : notes)
                if (s.at / 256 == n / 256) // the next block is not known yet
                    CHECK (std::abs (s.at - n) >= 47);
                else if (n < s.at)
                    CHECK (s.at - n >= 47);
    }
}

TEST_CASE ("Patterns stay within the voices of the synth and end every note")
{
    for (const auto& p : patterns())
    {
        INFO (p.name);
        std::set<int> down;
        size_t most = 0;
        for (const auto& e : p.events)
        {
            CHECK (e.beat <= p.beats);
            CHECK ((e.on ? down.insert (e.pitch).second : down.erase (e.pitch) == 1));
            most = std::max (most, down.size());
        }
        CHECK (down.empty());
        CHECK (most <= static_cast<size_t> (info (p.synth).voices));
        CHECK (p.beats * 0.5 <= 5.0);
    }
}

TEST_CASE ("Octave moves notes by octaves and every note ends where it began")
{
    CHECK (octaveShift (Synth::keys, 0) == -24); // 32'
    CHECK (octaveShift (Synth::keys, 2) == 0);   // 8'
    CHECK (octaveShift (Synth::keys, 5) == 36);  // 1'
    CHECK (octaveShift (Synth::bass, 0) == -24);
    CHECK (octaveShift (Synth::bass, 2) == 0);
    for (const auto s : { Synth::keys, Synth::bass })
        CHECK (octaveShift (s, Patch (s).value[static_cast<size_t> (info (s).findControl ("octave"))]) == 0);

    std::mt19937 random (5);
    NoteShift notes;
    std::map<int, int> down; // by pitch
    std::map<int, bool> keys;
    int shift = 0;
    for (int i = 0; i < 20000; ++i)
    {
        if (random() % 10 == 0)
            shift = 12 * (static_cast<int> (random() % 6) - 2);
        const int key = static_cast<int> (random() % 12) + (random() % 2 ? 0 : 116); // both ends of MIDI; keys an octave apart are never down together
        if (keys[key])
            --down[notes.finish (3, key, shift)];
        else
        {
            const int pitch = notes.begin (3, key, shift, [&] (int old) { --down[old]; });
            CHECK (pitch >= 0);
            CHECK (pitch <= 127);
            CHECK ((pitch - key) % 12 == 0);
            ++down[pitch];
        }
        keys[key] = ! keys[key];
    }
    for (const auto& [key, isDown] : keys)
        if (isDown)
            --down[notes.finish (3, key, shift)];
    for (const auto& [pitch, n] : down)
        CHECK (n == 0);
    // The same key again without an end in between, an octave lower
    int ended = -1;
    CHECK (notes.begin (0, 60, 0, [&] (int old) { ended = old; }) == 60);
    CHECK (notes.begin (0, 60, -12, [&] (int old) { ended = old; }) == 48);
    CHECK (ended == 60);
    CHECK (notes.finish (0, 60, 0) == 48);
}

TEST_CASE ("The audition ends its notes whenever it is stopped, restarted or runs out")
{
    std::mt19937 random (3);
    for (int round = 0; round < 300; ++round)
    {
        Audition audition;
        audition.setLoop (round % 2 == 0);
        std::map<int, int> down;
        const auto emit = [&] (int at, int pitch, bool on)
        {
            CHECK (at >= 0);
            CHECK (at < 512);
            down[pitch] += on ? 1 : -1;
            CHECK (down[pitch] >= 0);
            CHECK (down[pitch] <= 1);
        };
        for (int i = 0; i < 200; ++i)
        {
            if (random() % 40 == 0)
                audition.start (static_cast<int> (random() % patterns().size()));
            audition.process (512, 0.6 * rate, random() % 3 != 0, emit);
        }
        switch (round % 3)
        {
            case 0: audition.stop(); audition.process (512, 0.6 * rate, true, emit); break;
            case 1: audition.cancel (emit); break;
            default: audition.setLoop (false); for (int i = 0; i < 2000; ++i) audition.process (512, 0.6 * rate, true, emit); break;
        }
        CHECK_FALSE (audition.isActive());
        for (const auto& [pitch, n] : down)
            CHECK (n == 0);
    }
}

TEST_CASE ("The audition waits for the sound to arrive")
{
    Audition audition;
    int notes = 0;
    const auto emit = [&] (int, int, bool) { ++notes; };
    audition.start (0);
    CHECK (audition.isActive() == false); // until the audio thread has seen it
    for (int i = 0; i < 10; ++i)
        audition.process (512, 24000.0, false, emit);
    CHECK (notes == 0);
    CHECK (audition.isActive());
    audition.process (512, 24000.0, true, emit);
    CHECK (notes == 3);
}

TEST_CASE ("The dice stay in range, leave the hands alone and never roll something shrill")
{
    std::mt19937 random (11);
    for (const auto s : { Synth::keys, Synth::bass })
    {
        auto hands = Patch (s).hand;
        hands[0] = 13;
        std::set<std::string> texts;
        for (int i = 0; i < 1000; ++i)
        {
            const auto p = roll (s, hands, random);
            CHECK (p.hand == hands);
            CHECK (p.tags.size() >= 2);
            CHECK (patterns()[static_cast<size_t> (findPattern (s, p.play))].name == p.play);
            for (size_t c = 0; c < info (s).controls.size(); ++c)
                CHECK ((p.value[c] >= 0 && p.value[c] <= info (s).controls[c].last()));
            if (s == Synth::keys)
            {
                CHECK (p.value[keys::octave] <= 3);
                CHECK (p.value[keys::cutoff] <= 70);
                CHECK (p.value[keys::delayFeedback] <= 95);
            }
            texts.insert (p.toText (true));

            const auto v = vary (p, random);
            CHECK (v.hand == p.hand);
            CHECK (v.value != p.value);
            int moved = 0;
            for (size_t c = 0; c < info (s).controls.size(); ++c)
            {
                CHECK ((v.value[c] >= 0 && v.value[c] <= info (s).controls[c].last()));
                CHECK (std::abs (v.value[c] - p.value[c]) <= 60);
                moved += v.value[c] != p.value[c] ? 1 : 0;
            }
            CHECK (moved <= 6);
        }
        CHECK (texts.size() > 990);
    }
}

TEST_CASE ("A pitch knob is in tune around the middle and reaches an octave")
{
    for (int v = 0; v < 128; ++v)
    {
        CHECK (bass::semitones (v) == -bass::semitones (127 - v));
        if (v > 0)
            CHECK (bass::semitones (v) >= bass::semitones (v - 1));
        CHECK ((bass::semitones (v) == 0.0) == (v >= bass::tuneLow && v <= bass::tuneHigh));
    }
    CHECK (bass::tuningText (bass::inTune) == "In tune");
    CHECK (bass::tuningText (76) == "+12 ct");
    CHECK (bass::tuningText (12) == "-1 st");
    CHECK (bass::tuningText (121) == "+7 st");
    CHECK (bass::tuningText (0) == "-12 st");
    CHECK (bass::tuningText (127) == "+12 st");
}

TEST_CASE ("No sound detunes an oscillator to where nothing happens")
{
    for (const auto& p : factoryPatches())
        if (p.synth == Synth::bass)
            for (const int c : { bass::pitch1, bass::pitch2, bass::pitch3 })
            {
                INFO (p.name);
                CHECK ((p.value[static_cast<size_t> (c)] == bass::inTune || bass::semitones (p.value[static_cast<size_t> (c)]) != 0.0));
            }
}

/** What tools/found.py wrote; VOLCAMOS_FOUND says where. */
TEST_CASE ("The sounds found online can all be read")
{
    const char* const folder = std::getenv ("VOLCAMOS_FOUND");
    if (folder == nullptr)
        SKIP ("VOLCAMOS_FOUND is not set");
    std::set<std::string> known, names;
    for (const auto& g : tagGroups())
        for (const auto* t : g.tags)
            known.insert (t);
    for (const auto& file : std::filesystem::recursive_directory_iterator (folder))
    {
        if (file.path().extension() != ".volcamos")
            continue;
        std::ifstream in (file.path());
        const auto read = readPatch ({ std::istreambuf_iterator<char> (in), {} });
        INFO (file.path().string() << ' ' << read.problem);
        REQUIRE (read.patch);
        const auto& p = *read.patch;
        CHECK (read.skipped.empty());
        CHECK (names.insert (std::string (info (p.synth).id) + p.name).second);
        CHECK (p.tags.size() >= 2);
        for (const auto& t : p.tags)
            CHECK (known.contains (t));
        CHECK_FALSE (p.maker.empty());
        CHECK (p.source.starts_with ("https://"));
        CHECK_FALSE (p.licence.empty());
        CHECK (p.values == "exact");
        CHECK (patterns()[static_cast<size_t> (findPattern (p.synth, p.play))].name == p.play);
        CHECK (std::none_of (factoryPatches().begin(), factoryPatches().end(), [&] (const Patch& f) { return f.synth == p.synth && f.name == p.name; }));
    }
    CHECK (names.size() > 200);
}

TEST_CASE ("The factory bank is complete and different")
{
    std::set<std::string> known;
    for (const auto& g : tagGroups())
        for (const auto* t : g.tags)
            known.insert (t);
    std::map<Synth, std::vector<Patch>> bank;
    std::set<std::string> names;
    for (const auto& p : factoryPatches())
    {
        INFO (p.name);
        bank[p.synth].push_back (p);
        CHECK (names.insert (p.name).second);
        CHECK (p.tags.size() >= 2);
        for (const auto& t : p.tags)
            CHECK (known.contains (t));
        CHECK_FALSE (p.note.empty());
        CHECK (patterns()[static_cast<size_t> (findPattern (p.synth, p.play))].name == p.play);
    }
    for (const auto s : { Synth::keys, Synth::bass })
    {
        CHECK (bank[s].size() >= 40);
        for (size_t a = 0; a < bank[s].size(); ++a)
            for (size_t b = a + 1; b < bank[s].size(); ++b)
            {
                int apart = 0;
                for (size_t c = 0; c < info (s).controls.size(); ++c)
                    apart += std::abs (allCCs (bank[s][a])[c] - allCCs (bank[s][b])[c]);
                for (size_t h = 0; h < info (s).hands.size(); ++h)
                    apart += 8 * std::abs (bank[s][a].hand[h] - bank[s][b].hand[h]);
                INFO (bank[s][a].name << " and " << bank[s][b].name);
                CHECK (apart >= 60);
            }
    }
}

TEST_CASE ("Every factory file is read to the last line")
{
    for (const char* const* text = factoryPresetTexts; *text != nullptr; ++text)
        CHECK (readPatch (*text).skipped.empty());
}
