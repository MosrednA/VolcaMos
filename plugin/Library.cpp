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
        shownView = static_cast<View> (juce::jlimit (0, 2, xml->getIntAttribute ("view", static_cast<int> (View::both))));
        tags = xml->getBoolAttribute ("tags", false);
        for (const auto* f : xml->getChildWithTagNameIterator ("Favourite"))
            favourites.add (f->getStringAttribute ("name"));
        for (const auto s : { Synth::keys, Synth::bass })
            if (const auto* now = xml->getChildByName (juce::String ("Hands-") + info (s).id))
                for (size_t h = 0; h < info (s).hands.size(); ++h)
                    hands[static_cast<size_t> (s)][h] = juce::jlimit (-1, info (s).hands[h].last(), now->getIntAttribute (info (s).hands[h].id, -1));
    }
    refresh();
}

void Library::writeSettings()
{
    ++changes;
    juce::XmlElement xml ("VolcaMos");
    xml.setAttribute ("scale", scale);
    xml.setAttribute ("view", static_cast<int> (shownView));
    xml.setAttribute ("tags", tags ? 1 : 0);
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

void Library::setWindowScale (double s)
{
    scale = s;
    writeSettings();
}

void Library::setView (View v)
{
    shownView = v;
    writeSettings();
}

void Library::setTagsShown (bool b)
{
    tags = b;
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
        return "Saved, but Windows did not let go of " + oldFile.getFullPathName() + ".";
    if (before != after && favourites.contains (before))
    {
        favourites.removeString (before);
        favourites.addIfNotAlreadyThere (after);
        writeSettings();
    }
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
        if (favourites.contains (was))
        {
            favourites.removeString (was);
            writeSettings();
        }
        refresh();
    }
    return gone;
}
