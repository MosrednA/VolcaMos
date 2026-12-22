#pragma once

#include "Library.h"

#include "core/Audition.h"
#include "core/Dice.h"
#include "core/NoteShift.h"
#include "core/Sender.h"

/** One control of one volca as the host sees it. */
class Parameter : public juce::AudioProcessorParameterWithID
{
public:
    Parameter (volca::Synth, int control);

    int get() const { return value.load (std::memory_order_relaxed); }
    void set (int v) { setValueNotifyingHost (toNorm (v)); }
    float toNorm (int v) const { return static_cast<float> (v) / static_cast<float> (info.last()); }

    float getValue() const override { return toNorm (get()); }
    void setValue (float) override;
    float getDefaultValue() const override { return toNorm (info.initial); }
    int getNumSteps() const override { return info.last() + 1; }
    bool isDiscrete() const override { return ! info.choices.empty(); }
    juce::String getText (float, int) const override;
    float getValueForText (const juce::String&) const override;

    const volca::Synth synth;
    const int control;
    const volca::Control& info;

private:
    std::atomic<int> value;
};

/** What the user writes with a sound. */
struct Label { juce::String name, note; std::vector<std::string> tags; std::string play; };

/** When a sound is chosen and the host stands still, a pattern plays it. */
enum class Listen { off, once, loop };

class VolcaMosProcessor : public juce::AudioProcessor
{
public:
    VolcaMosProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void updateTrackProperties (const TrackProperties&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VolcaMos"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Current"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Which volca is on this track
    volca::Synth synth() const { return static_cast<volca::Synth> (current.load()); }
    void setSynth (volca::Synth);
    int channel (volca::Synth s) const { return channels[static_cast<size_t> (s)].load(); }
    void setChannel (volca::Synth s, int c) { channels[static_cast<size_t> (s)].store (juce::jlimit (1, 16, c)); ++changes; }

    // The sound of that volca
    volca::Patch capture() const { return capture (synth()); }
    /** A sound chosen by the user: remembered for undo, sent, and heard. */
    void load (const volca::Patch&);
    void roll();
    void vary();
    void sendAll() { sendEverything.store (true); }
    /** Keeps the present sound for undo. Call it before a change. */
    void remember();
    bool undo() { return travel (past[index()], future[index()]); }
    bool redo() { return travel (future[index()], past[index()]); }
    bool canUndo() const { return ! past[index()].empty(); }
    bool canRedo() const { return ! future[index()].empty(); }
    /** Whether a knob or a hand control moved since the sound was loaded. */
    bool isEdited() const;
    void setHand (int hand, int value);
    /** An empty sheet: every control at its start, the hands as the synth stands. */
    void startNew();
    /** The user's sound that is loaded, if it is one of theirs. */
    const Library::Entry* loadedFromUser() const;
    /** Saves the present sound as one of the user's; returns what went wrong. */
    juce::String saveAs (const Label&);
    /** The same, in the place of one the user has. */
    juce::String saveOver (const Library::Entry&, const Label&);

    // Hearing it
    Listen listen() const { return static_cast<Listen> (listening.load()); }
    void setListen (Listen);
    void play() { play (capture().play); }
    void play (const std::string& pattern);
    void stopListening() { audition.stop(); }
    bool isHeard() const { return audition.isActive(); }
    bool hostPlays() const { return hostIsPlaying.load(); }
    /** Ends the audition and waits for the audio thread to send the last note-offs. */
    void finishListening();

    Parameter& param (volca::Synth s, int control) const { return *list[static_cast<size_t> (s)][static_cast<size_t> (control)]; }
    /** Goes up whenever something other than a parameter changed. */
    int revision() const { return changes.load(); }

    juce::SharedResourcePointer<Library> library;

private:
    size_t index() const { return static_cast<size_t> (current.load()); }
    volca::Patch capture (volca::Synth) const;
    volca::Patch labelled (const Label&) const;
    void apply (const volca::Patch&, bool withExpression);
    bool travel (std::vector<volca::Patch>& from, std::vector<volca::Patch>& to);
    template <typename Emit>
    void adoptTarget (Emit&&);
    /** Puts the notes of the track in the register of the sound. */
    void moveNotes (juce::MidiBuffer&, int semitones);

    std::array<std::vector<Parameter*>, volca::numSynths> list;
    mutable juce::CriticalSection soundLock;
    /** Names, tags and hand positions; for the numbers, what they were when loaded. */
    std::array<volca::Patch, volca::numSynths> loaded { volca::Patch (volca::Synth::keys), volca::Patch (volca::Synth::bass) };
    std::array<std::array<int, volca::maxHands>, volca::numSynths> wantedHands;
    std::array<std::vector<volca::Patch>, volca::numSynths> past, future;
    std::mt19937 random { std::random_device{}() };

    std::atomic<int> current { 0 }, listening { static_cast<int> (Listen::once) }, changes { 0 };
    std::array<std::atomic<int>, volca::numSynths> channels;
    std::atomic<bool> sendEverything { false }, hostIsPlaying { false };
    std::atomic<bool> synthChosen { false };
    volca::Audition audition;

    // Audio thread
    volca::Sender sender;
    std::vector<int> busy;
    juce::MidiBuffer moved;
    volca::NoteShift trackNotes, auditionNotes;
    volca::Synth target = volca::Synth::keys;
    int targetChannel = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VolcaMosProcessor)
};
