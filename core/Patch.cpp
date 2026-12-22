#include "Patch.h"

#include <algorithm>
#include <charconv>
#include <sstream>
#include <stdexcept>

namespace volca
{

extern const char* const factoryPresetTexts[];

namespace
{
std::string trim (const std::string& s)
{
    const auto from = s.find_first_not_of (" \t\r");
    return from == std::string::npos ? std::string() : s.substr (from, s.find_last_not_of (" \t\r") - from + 1);
}

std::optional<int> wholeNumber (std::string_view s, int low, int high)
{
    int v = 0;
    const auto [end, error] = std::from_chars (s.data(), s.data() + s.size(), v);
    if (error != std::errc() || end != s.data() + s.size() || v < low || v > high)
        return std::nullopt;
    return v;
}

template <typename Names>
std::optional<int> choiceNamed (const Names& names, const std::string& text)
{
    for (size_t i = 0; i < names.size(); ++i)
        if (text == names[i])
            return static_cast<int> (i);
    return std::nullopt;
}

std::optional<int> readControl (const Control& c, const std::string& text)
{
    if (c.choices.empty())
        return wholeNumber (text, 0, 127);
    std::vector<std::string> names;
    for (const auto& choice : c.choices)
        names.emplace_back (choice.name);
    return choiceNamed (names, text);
}

std::optional<int> readHand (const Hand& h, const std::string& text)
{
    if (! h.choices.empty())
        return choiceNamed (h.choices, text);
    const auto colon = text.find (':');
    const auto hour = wholeNumber (std::string_view (text).substr (0, colon), 1, 12);
    if (! hour)
        return std::nullopt;
    int half = 0;
    if (colon != std::string::npos)
    {
        const auto minutes = text.substr (colon + 1);
        if (minutes != "00" && minutes != "30")
            return std::nullopt;
        half = minutes == "30" ? 1 : 0;
    }
    const int position = ((*hour >= 7 ? *hour : *hour + 12) - 7) * 2 + half;
    return position <= Hand::lastOnClock ? std::optional (position) : std::nullopt;
}
} // namespace

std::string controlText (const Control& c, int value)
{
    return c.choices.empty() ? std::to_string (value) : c.choices[static_cast<size_t> (value)].name;
}

std::string handText (const Hand& h, int value)
{
    if (! h.choices.empty())
        return h.choices[static_cast<size_t> (value)];
    const int hour = 7 + value / 2;
    return std::to_string (hour > 12 ? hour - 12 : hour) + (value % 2 == 0 ? ":00" : ":30");
}

const std::vector<TagGroup>& tagGroups()
{
    static const std::vector<TagGroup> list {
        { "Kind", { "Bass", "Pad", "Keys", "Pluck", "Stab", "Lead", "Drone", "Effect" } },
        { "Sound", { "Dark", "Warm", "Soft", "Hollow", "Voice", "Metallic", "Dirty", "Strange" } },
        { "Moves", { "Still", "Slow", "Gliding", "Pulsing", "Wobble", "Echo" } } };
    return list;
}

Patch::Patch (Synth s) : synth (s), play (s == Synth::keys ? "Chord" : "Line")
{
    const auto& i = info (s);
    for (size_t c = 0; c < i.controls.size(); ++c)
        value[c] = i.controls[c].initial;
    for (size_t h = 0; h < i.hands.size(); ++h)
        hand[h] = i.hands[h].initial;
}

bool Patch::hasTag (std::string_view tag) const { return std::find (tags.begin(), tags.end(), tag) != tags.end(); }

std::string Patch::toText (bool everything) const
{
    const auto& i = info (synth);
    std::ostringstream out;
    out << "volcamos 1\nsynth " << i.id << "\nname " << name << '\n';
    if (! note.empty())
        out << "note " << note << '\n';
    for (size_t t = 0; t < tags.size(); ++t)
        out << (t == 0 ? "tags " : ", ") << tags[t] << (t + 1 == tags.size() ? "\n" : "");
    out << "play " << play << '\n';
    for (const auto& [key, text] : { std::pair { "maker", &maker }, { "source", &source }, { "licence", &licence }, { "values", &values } })
        if (! text->empty())
            out << key << ' ' << *text << '\n';
    for (size_t c = 0; c < i.controls.size(); ++c)
        if (everything || i.controls[c].inPreset)
            out << i.controls[c].id << ' ' << controlText (i.controls[c], value[c]) << '\n';
    for (size_t h = 0; h < i.hands.size(); ++h)
        out << "hand " << i.hands[h].id << ' ' << handText (i.hands[h], hand[h]) << '\n';
    return out.str();
}

ReadPatch readPatch (const std::string& text)
{
    ReadPatch result;
    const auto fail = [&] (std::string why) { result.patch.reset(); result.problem = std::move (why); return result; };

    std::istringstream in (text);
    std::string line;
    if (! std::getline (in, line) || trim (line) != "volcamos 1")
        return fail ("This is not a VolcaMos preset.");
    if (! std::getline (in, line) || (trim (line) != "synth keys" && trim (line) != "synth bass"))
        return fail ("The second line must say which synth it is for.");
    auto& patch = result.patch.emplace (trim (line) == "synth keys" ? Synth::keys : Synth::bass);
    const auto& i = info (patch.synth);

    while (std::getline (in, line))
    {
        line = trim (line);
        if (line.empty())
            continue;
        const auto space = line.find (' ');
        const auto key = line.substr (0, space);
        const auto rest = space == std::string::npos ? std::string() : trim (line.substr (space + 1));
        if (key == "name") patch.name = rest;
        else if (key == "note") patch.note = rest;
        else if (key == "play") patch.play = rest;
        else if (key == "maker") patch.maker = rest;
        else if (key == "source") patch.source = rest;
        else if (key == "licence") patch.licence = rest;
        else if (key == "values") patch.values = rest;
        else if (key == "tags")
        {
            std::istringstream list (rest);
            for (std::string tag; std::getline (list, tag, ',');)
                if (tag = trim (tag); ! tag.empty())
                    patch.tags.push_back (tag);
        }
        else if (key == "hand")
        {
            const auto gap = rest.find (' ');
            const int h = i.findHand (rest.substr (0, gap));
            if (h < 0)
            {
                result.skipped.push_back (line);
                continue;
            }
            const auto v = readHand (i.hands[static_cast<size_t> (h)], gap == std::string::npos ? std::string() : trim (rest.substr (gap + 1)));
            if (! v)
                return fail ("Not a position: " + line);
            patch.hand[static_cast<size_t> (h)] = *v;
        }
        else if (const int c = i.findControl (key); c >= 0)
        {
            const auto v = readControl (i.controls[static_cast<size_t> (c)], rest);
            if (! v)
                return fail ("Not a value: " + line);
            patch.value[static_cast<size_t> (c)] = *v;
        }
        else
            result.skipped.push_back (line);
    }
    return result;
}

const std::vector<Patch>& factoryPatches()
{
    static const std::vector<Patch> patches = []
    {
        std::vector<Patch> list;
        for (const char* const* text = factoryPresetTexts; *text != nullptr; ++text)
        {
            auto read = readPatch (*text);
            if (! read.patch)
                throw std::logic_error (read.problem); // a test reads them all
            list.push_back (std::move (*read.patch));
        }
        return list;
    }();
    return patches;
}

} // namespace volca
