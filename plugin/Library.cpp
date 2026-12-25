#include "Platform.h"
#include "Library.h"

using namespace volca;

juce::File Library::root()
{
    if (otherRoot() != juce::File())
        return otherRoot();
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VolcaMos");
}

juce::File Library::fileFor (Synth s, const juce::String& name) const
{
    return folder().getChildFile (info (s).id).getChildFile (juce::File::createLegalFileName (name.trim()) + ".volcamos");
}

Library::Library()
{
    for (auto& h : hands)
        h.fill (-1);
    if (const auto xml = juce::parseXML (root().getChildFile ("Settings.xml")); xml != nullptr && xml->hasTagName ("VolcaMos"))
    {
        scale = juce::jlimit (0.0, 2.0, xml->getDoubleAttribute ("scale", 0.0));
        tags = xml->getBoolAttribute ("tags", false);
        withList = xml->getBoolAttribute ("list", true);
        for (const auto* f : xml->getChildWithTagNameIterator ("Favourite"))
            favourites.add (f->getStringAttribute ("name"));
        for (const auto s : { Synth::keys, Synth::bass })
            if (const auto* now = xml->getChildByName (juce::String ("Hands-") + info (s).id))
                for (size_t h = 0; h < info (s).hands.size(); ++h)
                    hands[static_cast<size_t> (s)][h] = juce::jlimit (-1, info (s).hands[h].last(), now->getIntAttribute (info (s).hands[h].id, -1));
    }
    readTags();
    refresh();
}

void Library::writeSettings()
{
    ++changes;
    juce::XmlElement xml ("VolcaMos");
    xml.setAttribute ("scale", scale);
    xml.setAttribute ("tags", tags ? 1 : 0);
    xml.setAttribute ("list", withList ? 1 : 0);
    for (const auto& name : favourites)
        xml.createNewChildElement ("Favourite")->setAttribute ("name", name);
    for (const auto s : { Synth::keys, Synth::bass })
    {
        auto* now = xml.createNewChildElement (juce::String ("Hands-") + info (s).id);
        for (size_t h = 0; h < info (s).hands.size(); ++h)
            now->setAttribute (info (s).hands[h].id, hands[static_cast<size_t> (s)][h]);
    }
    if (root().createDirectory())
        xml.writeTo (root().getChildFile ("Settings.xml"));
}

/** A file of their own: a DAW that has an older version loaded writes the settings without them. */
void Library::readTags()
{
    if (const auto xml = juce::parseXML (root().getChildFile ("Tags.xml")); xml != nullptr && xml->hasTagName ("VolcaMosTags"))
        for (const auto* t : xml->getChildWithTagNameIterator ("Tag"))
        {
            OwnTag tag { t->getStringAttribute ("name").trim(), {} };
            if (tagProblem (tag.name).isNotEmpty())
                continue;
            for (const auto* s : t->getChildWithTagNameIterator ("Sound"))
                tag.sounds.addIfNotAlreadyThere (s->getStringAttribute ("name"));
            tagged.push_back (std::move (tag));
        }
}

void Library::writeTags()
{
    ++changes;
    std::sort (tagged.begin(), tagged.end(), [] (const OwnTag& a, const OwnTag& b) { return a.name.compareNatural (b.name) < 0; });
    juce::XmlElement xml ("VolcaMosTags");
    for (const auto& tag : tagged)
    {
        auto* t = xml.createNewChildElement ("Tag");
        t->setAttribute ("name", tag.name);
        for (const auto& sound : tag.sounds)
            t->createNewChildElement ("Sound")->setAttribute ("name", sound);
    }
    if (root().createDirectory())
        xml.writeTo (root().getChildFile ("Tags.xml"));
}

juce::String Library::tagProblem (const juce::String& name) const
{
    if (name.isEmpty() || name.length() > longestTag)
        return "A tag has 1 to " + juce::String (longestTag) + " letters.";
    juce::StringArray taken { filters::handsOff, filters::favourites, filters::own, filters::foundOnline, filters::yours };
    for (const auto& group : tagGroups())
        for (const auto* tag : group.tags)
            taken.add (tag);
    for (const auto& tag : tagged)
        taken.add (tag.name);
    const int at = taken.indexOf (name, true);
    return at < 0 ? juce::String() : "There is already a tag " + taken[at] + ".";
}

juce::StringArray Library::ownTagsOf (const Patch& p) const
{
    juce::StringArray names;
    for (const auto& tag : tagged)
        if (tag.sounds.contains (key (p)))
            names.add (tag.name);
    return names;
}

juce::StringArray Library::tagsOf (const Patch& p) const
{
    juce::StringArray names;
    for (const auto& tag : p.tags)
        names.add (juce::String::fromUTF8 (tag.c_str()));
    for (const auto& tag : ownTagsOf (p))
        names.addIfNotAlreadyThere (tag);
    return names;
}

juce::String Library::addTag (juce::String& name)
{
    name = name.trim();
    for (const auto& tag : tagged)
        if (tag.name.equalsIgnoreCase (name))
        {
            name = tag.name;
            return {};
        }
    if (const auto problem = tagProblem (name); problem.isNotEmpty())
        return problem;
    tagged.push_back ({ name, {} });
    writeTags();
    return {};
}

juce::String Library::renameTag (const juce::String& from, const juce::String& to)
{
    const auto name = to.trim();
    const auto tag = std::find_if (tagged.begin(), tagged.end(), [&] (const OwnTag& t) { return t.name == from; });
    if (tag == tagged.end())
        return "The tag " + from + " is gone.";
    if (! name.equalsIgnoreCase (from)) // only other capitals is no clash with itself
        if (const auto problem = tagProblem (name); problem.isNotEmpty())
            return problem;
    tag->name = name;
    writeTags();
    return {};
}

void Library::removeTag (const juce::String& name)
{
    if (std::erase_if (tagged, [&] (const OwnTag& t) { return t.name == name; }) > 0)
        writeTags();
}

void Library::setOwnTags (const Patch& p, const juce::StringArray& names)
{
    if (ownTagsOf (p) == names)
        return;
    for (auto& tag : tagged)
        if (names.contains (tag.name))
            tag.sounds.addIfNotAlreadyThere (key (p));
        else
            tag.sounds.removeString (key (p));
    writeTags();
}

void Library::moveSound (const juce::String& before, const juce::String& after)
{
    if (favourites.contains (before))
    {
        favourites.removeString (before);
        if (after.isNotEmpty())
            favourites.addIfNotAlreadyThere (after);
        writeSettings();
    }
    bool moved = false;
    for (auto& tag : tagged)
        if (tag.sounds.contains (before))
        {
            tag.sounds.removeString (before);
            if (after.isNotEmpty())
                tag.sounds.addIfNotAlreadyThere (after);
            moved = true;
        }
    if (moved)
        writeTags();
}

void Library::setWindowScale (double s)
{
    scale = s;
    writeSettings();
}

void Library::setTagsShown (bool b)
{
    tags = b;
    writeSettings();
}

void Library::setListShown (bool b)
{
    withList = b;
    writeSettings();
}

void Library::setHandNow (Synth s, int hand, int value)
{
    auto& now = hands[static_cast<size_t> (s)][static_cast<size_t> (hand)];
    if (now == value)
        return;
    now = value;
    writeSettings();
}

std::array<int, maxHands> Library::handsOr (const Patch& p) const
{
    auto result = p.hand;
    for (size_t h = 0; h < info (p.synth).hands.size(); ++h)
        if (const int now = handNow (p.synth, static_cast<int> (h)); now >= 0)
            result[h] = now;
    return result;
}

int Library::toTurn (const Patch& p) const
{
    int count = 0;
    for (size_t h = 0; h < info (p.synth).hands.size(); ++h)
        count += handNow (p.synth, static_cast<int> (h)) != p.hand[h] ? 1 : 0;
    return count;
}

void Library::toggleFavourite (const Patch& p)
{
    const auto k = key (p);
    if (favourites.contains (k))
        favourites.removeString (k);
    else
        favourites.add (k);
    writeSettings();
}

void Library::refresh()
{
    ++changes;
    list.clear();
    for (const auto& p : factoryPatches())
        list.push_back ({ p, {}, Origin::own });
    readFolder (root().getChildFile ("Found"), Origin::found);
    readFolder (folder(), Origin::user);
}

void Library::readFolder (const juce::File& from, Origin origin)
{
    auto files = from.findChildFiles (juce::File::findFiles, true, "*.volcamos");
    files.sort();
    for (const auto& file : files)
        if (auto read = readPatch (file.loadFileAsString().toStdString()); read.patch)
            list.push_back ({ std::move (*read.patch), file, origin });
}

const Library::Entry* Library::find (Synth s, const juce::String& name) const
{
    for (auto e = list.rbegin(); e != list.rend(); ++e) // the user's before the others
        if (e->patch.synth == s && e->name() == name)
            return &*e;
    return nullptr;
}

juce::String Library::save (const Patch& patch)
{
    const auto file = fileFor (patch.synth, juce::String::fromUTF8 (patch.name.c_str()));
    if (const auto made = file.getParentDirectory().createDirectory(); made.failed())
        return "Cannot make the folder " + file.getParentDirectory().getFullPathName() + ": " + made.getErrorMessage();
    if (! file.replaceWithText (juce::String::fromUTF8 (patch.toText (false).c_str()), false, false, "\n"))
        return "Cannot write " + file.getFullPathName() + ".";
    refresh();
    return {};
}

juce::String Library::replace (const Entry& old, const Patch& patch)
{
    jassert (old.isUser() && old.patch.synth == patch.synth);
    const auto before = key (old.patch), after = key (patch);
    const auto oldFile = old.file; // `old` may be in the list that save() reads again
    if (const auto problem = save (patch); problem.isNotEmpty())
        return problem;
    if (oldFile != fileFor (patch.synth, juce::String::fromUTF8 (patch.name.c_str())) && ! oldFile.moveToTrash())
        return "Saved, but " + platform::os + " did not let go of " + oldFile.getFullPathName() + ".";
    if (before != after)
        moveSound (before, after);
    refresh();
    return {};
}

juce::String Library::freeName (Synth s, const juce::String& name) const
{
    auto free = name;
    for (int n = 2; find (s, free) != nullptr || exists (s, free); ++n)
        free = name + " " + juce::String (n);
    return free;
}

bool Library::remove (const Entry& e)
{
    const auto was = key (e.patch);
    const bool gone = e.isUser() && e.file.moveToTrash();
    if (gone)
    {
        moveSound (was, {});
        refresh();
    }
    return gone;
}
