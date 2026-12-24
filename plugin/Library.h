#pragma once

#include "core/Patch.h"

#include <juce_audio_utils/juce_audio_utils.h>

/** What the browser narrows the list down by, besides tags. A tag cannot have one of these names. */
namespace filters
{
inline const juce::String handsOff { "Hands off" }, favourites { "Favourites" }, own { "VolcaMos" }, foundOnline { "Found online" }, yours { "Yours" };
}

/** VolcaMos's own sounds, the ones found online (Documents/VolcaMos/Found, put
    there by tools/found.py) and the user's (Documents/VolcaMos/Presets). Also what belongs to the user and not to a
    project: favourites, their own tags, the window's size and how the synths stand right now.

    All instances in a process share one (juce::SharedResourcePointer). */
class Library
{
public:
    enum class Origin { own, found, user };
    struct Entry
    {
        volca::Patch patch;
        juce::File file; ///< empty for one of VolcaMos's own
        Origin origin;
        bool isUser() const { return origin == Origin::user; }
        /** Who to name with the sound. */
        juce::String maker() const { return ! patch.maker.empty() ? juce::String::fromUTF8 (patch.maker.c_str()) : isUser() ? "You" : "VolcaMos"; }
        juce::String name() const { return juce::String::fromUTF8 (patch.name.c_str()); }
    };

    Library();

    void refresh();
    const std::vector<Entry>& entries() const { return list; }
    bool hasFound() const { return std::any_of (list.begin(), list.end(), [] (const Entry& e) { return e.origin == Origin::found; }); }
    const Entry* find (volca::Synth, const juce::String& name) const;

    /** Writes a sound; an existing file of that name is replaced. Returns what
        went wrong, empty when nothing did. */
    juce::String save (const volca::Patch&);
    bool exists (volca::Synth s, const juce::String& name) const { return fileFor (s, name).existsAsFile(); }
    /** Writes a sound over one of the user's, which may get another name. */
    juce::String replace (const Entry&, const volca::Patch&);
    /** To the Recycle Bin or Trash; only the user's own. */
    bool remove (const Entry&);
    /** A name no sound of this volca has: the name itself, or with a number. */
    juce::String freeName (volca::Synth, const juce::String& name) const;
    juce::File folder() const { return root().getChildFile ("Presets"); }

    bool isFavourite (const volca::Patch& p) const { return favourites.contains (key (p)); }
    void toggleFavourite (const volca::Patch&);

    /** The user's own tags, by name. They are kept apart from the sounds, so that
        they fit on every sound, also on those that are not the user's. */
    struct OwnTag { juce::String name; juce::StringArray sounds; };
    static constexpr int longestTag = 24;
    const std::vector<OwnTag>& ownTags() const { return tagged; }
    juce::StringArray ownTagsOf (const volca::Patch&) const;
    /** The sound's tags and then the user's. */
    juce::StringArray tagsOf (const volca::Patch&) const;
    /** Makes a tag, or finds the one with this name; `name` is then as it is kept.
        Returns why it cannot be, empty when it can. */
    juce::String addTag (juce::String& name);
    juce::String renameTag (const juce::String& from, const juce::String& to);
    void removeTag (const juce::String& name);
    /** These and no others. Names that are not a tag of the user are left out. */
    void setOwnTags (const volca::Patch&, const juce::StringArray& names);

    double windowScale() const { return scale; }
    void setWindowScale (double);
    /** Whether the tags are open; a new window opens the way the last one was left. */
    bool tagsShown() const { return tags; }
    void setTagsShown (bool);
    /** Whether the list of sounds is there; kept the same way. */
    bool listShown() const { return withList; }
    void setListShown (bool);

    /** Where the user last said a hand control stands; -1 when they never did. */
    int handNow (volca::Synth s, int hand) const { return hands[static_cast<size_t> (s)][static_cast<size_t> (hand)]; }
    void setHandNow (volca::Synth, int hand, int value);
    /** The sound's own positions where the synth's are not known. */
    std::array<int, volca::maxHands> handsOr (const volca::Patch&) const;
    /** Whether the user ever said how this synth stands. Until then every sound would ask for everything. */
    bool handsKnown (volca::Synth s) const { return std::any_of (hands[static_cast<size_t> (s)].begin(), hands[static_cast<size_t> (s)].end(), [] (int h) { return h >= 0; }); }
    /** How many controls have to be turned by hand for this sound. */
    int toTurn (const volca::Patch&) const;

    /** Goes up when anything here changed, for the other windows. */
    int revision() const { return changes; }

    /** Tests and the snapshot tool keep their files somewhere else. */
    static void useRoot (const juce::File& f) { otherRoot() = f; }

private:
    static juce::File& otherRoot() { static juce::File f; return f; }
    static juce::File root();
    static juce::String key (const volca::Patch& p) { return juce::String (volca::info (p.synth).id) + "/" + juce::String::fromUTF8 (p.name.c_str()); }
    juce::File fileFor (volca::Synth, const juce::String& name) const;
    void readFolder (const juce::File&, Origin);
    void writeSettings();
    void readTags();
    void writeTags();
    juce::String tagProblem (const juce::String& name) const;
    /** A sound got another name, or none when it is gone. */
    void moveSound (const juce::String& before, const juce::String& after);

    std::vector<Entry> list;
    juce::StringArray favourites;
    std::vector<OwnTag> tagged;
    std::array<std::array<int, volca::maxHands>, volca::numSynths> hands;
    double scale = 0.0;
    bool withList = true;
    bool tags = false;
    int changes = 0;
};
