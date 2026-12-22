#include "Processor.h"

#include "ui/Editor.h"

using namespace volca;

namespace
{
juce::String hostName (Synth s, const Control& c)
{
    const juce::String section (c.section), name (c.name);
    return juce::String (s == Synth::keys ? "Keys " : "Bass ") + (section == "Level" || section == "Notes" || section == "Pitch" ? name : section + " " + name);
}

constexpr double slowestAudition = 80.0, fastestAudition = 140.0;
} // namespace

Parameter::Parameter (Synth s, int c)
    : juce::AudioProcessorParameterWithID (juce::ParameterID (juce::String (volca::info (s).id) + "." + volca::info (s).controls[static_cast<size_t> (c)].id, 1),
                                           hostName (s, volca::info (s).controls[static_cast<size_t> (c)])),
      synth (s),
      control (c),
      info (volca::info (s).controls[static_cast<size_t> (c)]),
      value (info.initial)
{
}

void Parameter::setValue (float v)
{
    value.store (juce::jlimit (0, info.last(), juce::roundToInt ((std::isfinite (v) ? v : getDefaultValue()) * static_cast<float> (info.last()))), std::memory_order_relaxed);
}

juce::String Parameter::getText (float v, int) const
{
    return juce::String (controlText (info, juce::jlimit (0, info.last(), juce::roundToInt (v * static_cast<float> (info.last())))));
}

float Parameter::getValueForText (const juce::String& text) const
{
    for (int i = 0; ! info.choices.empty() && i <= info.last(); ++i)
        if (text.trim() == info.choices[static_cast<size_t> (i)].name)
            return toNorm (i);
    return toNorm (juce::jlimit (0, info.last(), text.getIntValue()));
}

VolcaMosProcessor::VolcaMosProcessor()
    : juce::AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (const auto s : { Synth::keys, Synth::bass })
    {
        const auto i = static_cast<size_t> (s);
        channels[i].store (info (s).channel);
        wantedHands[i] = loaded[i].hand;
        for (int c = 0; c < static_cast<int> (info (s).controls.size()); ++c)
        {
            auto p = std::make_unique<Parameter> (s, c);
            list[i].push_back (p.get());
            addParameter (p.release());
        }
    }
    busy.reserve (4096);
    moved.ensureSize (16384);
}

void VolcaMosProcessor::prepareToPlay (double rate, int)
{
    sender.prepare (rate);
    audition.stop(); // notes that were down get their end in the next block
}

bool VolcaMosProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto out = layout.getMainOutputChannelSet();
    return layout.getMainInputChannelSet() == out && (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono());
}

/** Another volca or channel: the old one gets the end of its notes, the new one everything. */
template <typename Emit>
void VolcaMosProcessor::adoptTarget (Emit&& emit)
{
    const auto s = synth();
    const int c = channel (s);
    if (s == target && c == targetChannel)
        return;
    audition.endNotes (emit);
    target = s;
    targetChannel = c;
    sender.resend();
}

void VolcaMosProcessor::moveNotes (juce::MidiBuffer& midi, int semitones)
{
    moved.clear();
    for (const auto m : midi)
    {
        const int kind = m.data[0] & 0xF0, channel = m.data[0] & 0x0F;
        if (m.numBytes != 3 || kind < 0x80 || kind > 0xA0)
        {
            moved.addEvent (m.data, m.numBytes, m.samplePosition);
            continue;
        }
        const int key = m.data[1];
        int pitch = 0;
        if (kind == 0x90 && m.data[2] > 0)
            pitch = trackNotes.begin (channel, key, semitones, [&] (int old) { moved.addEvent (juce::MidiMessage::noteOff (channel + 1, old), m.samplePosition); });
        else
            pitch = kind == 0xA0 ? trackNotes.find (channel, key, semitones) : trackNotes.finish (channel, key, semitones);
        const juce::uint8 data[] { m.data[0], static_cast<juce::uint8> (pitch), m.data[2] };
        moved.addEvent (data, 3, m.samplePosition);
    }
    midi.swapWith (moved);
}

void VolcaMosProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    const int count = audio.getNumSamples();
    bool playing = false;
    double bpm = 120.0;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
        {
            playing = position->getIsPlaying();
            bpm = position->getBpm().orFallback (bpm);
        }

    const auto shift = [this] (Synth s) { return octaveShift (s, param (s, s == Synth::keys ? static_cast<int> (keys::octave) : static_cast<int> (bass::octave)).get()); };
    moveNotes (midi, shift (synth()));

    busy.clear();
    const auto occupy = [this] (int at) { if (busy.size() < busy.capacity()) busy.push_back (at); };
    bool played = false;
    for (const auto m : midi)
    {
        occupy (m.samplePosition);
        played = played || (m.numBytes == 3 && (m.data[0] & 0xF0) == 0x90 && m.data[2] > 0);
    }

    const auto note = [&] (int at, int key, bool on)
    {
        const int pitch = on ? auditionNotes.begin (targetChannel - 1, key, shift (target), [] (int) {}) : auditionNotes.finish (targetChannel - 1, key, shift (target));
        midi.addEvent (on ? juce::MidiMessage::noteOn (targetChannel, pitch, static_cast<juce::uint8> (100)) : juce::MidiMessage::noteOff (targetChannel, pitch), at);
        occupy (at);
    };
    adoptTarget (note);
    if (sendEverything.exchange (false) || (playing && ! hostIsPlaying.load()))
        sender.resend();
    hostIsPlaying.store (playing);
    if (playing || played) // the song, or the user's own keys
        audition.cancel (note);
    else
        audition.process (count, getSampleRate() * 60.0 / juce::jlimit (slowestAudition, fastestAudition, bpm), sender.isIdle(), note);

    std::sort (busy.begin(), busy.end());
    std::array<int, maxControls> wanted {};
    const auto& parameters = list[static_cast<size_t> (target)];
    for (size_t c = 0; c < parameters.size(); ++c)
        wanted[c] = parameters[c]->info.toCC (parameters[c]->get());
    sender.process (info (target), wanted, busy, count, [&] (int at, int cc, int value) { midi.addEvent (juce::MidiMessage::controllerEvent (targetChannel, cc, value), at); });
}

void VolcaMosProcessor::processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer& midi)
{
    moveNotes (midi, 0); // as played, and what still sounds ends where it began
    audition.cancel ([&] (int at, int key, bool) { midi.addEvent (juce::MidiMessage::noteOff (targetChannel, auditionNotes.finish (targetChannel - 1, key, 0)), at); });
    sender.resend();
}

/** A new instance on a track called "volca bass" is a volca bass. */
void VolcaMosProcessor::updateTrackProperties (const TrackProperties& track)
{
    if (synthChosen.load() || ! track.name.has_value())
        return;
    const bool saysBass = track.name->containsIgnoreCase ("bass"), saysKeys = track.name->containsIgnoreCase ("keys");
    if (saysBass != saysKeys)
    {
        current.store (static_cast<int> (saysBass ? Synth::bass : Synth::keys));
        ++changes;
    }
}

void VolcaMosProcessor::setSynth (Synth s)
{
    synthChosen.store (true);
    current.store (static_cast<int> (s));
    ++changes;
}

juce::AudioProcessorEditor* VolcaMosProcessor::createEditor() { return new Editor (*this); }

Patch VolcaMosProcessor::capture (Synth s) const
{
    const auto i = static_cast<size_t> (s);
    const juce::ScopedLock lock (soundLock);
    Patch p = loaded[i];
    p.hand = wantedHands[i];
    for (size_t c = 0; c < list[i].size(); ++c)
        p.value[c] = list[i][c]->get();
    return p;
}

void VolcaMosProcessor::apply (const Patch& patch, bool withExpression)
{
    const auto i = static_cast<size_t> (patch.synth);
    {
        const juce::ScopedLock lock (soundLock);
        loaded[i] = patch;
        wantedHands[i] = patch.hand;
    }
    for (size_t c = 0; c < list[i].size(); ++c)
        if (auto& p = *list[i][c]; (withExpression || p.info.inPreset) && p.get() != patch.value[c])
            p.set (patch.value[c]);
    ++changes;
}

bool VolcaMosProcessor::isEdited() const
{
    const auto now = capture();
    const juce::ScopedLock lock (soundLock);
    const auto& was = loaded[index()];
    for (size_t c = 0; c < list[index()].size(); ++c)
        if (list[index()][c]->info.inPreset && now.value[c] != was.value[c])
            return true;
    return now.hand != was.hand;
}

void VolcaMosProcessor::load (const Patch& patch)
{
    synthChosen.store (true);
    remember();
    apply (patch, false);
    sendAll(); // everything: a knob on the synth may have been turned by hand
    if (listen() != Listen::off)
        play();
}

void VolcaMosProcessor::roll()
{
    const auto now = capture();
    load (volca::roll (now.synth, library->handsOr (now), random));
}

void VolcaMosProcessor::vary() { load (volca::vary (capture(), random)); }

void VolcaMosProcessor::setHand (int hand, int value)
{
    {
        const juce::ScopedLock lock (soundLock);
        wantedHands[index()][static_cast<size_t> (hand)] = value;
    }
    ++changes;
}

void VolcaMosProcessor::startNew()
{
    Patch p (synth());
    p.name = "New sound";
    p.hand = library->handsOr (p);
    load (p);
}

const Library::Entry* VolcaMosProcessor::loadedFromUser() const
{
    const auto* e = library->find (synth(), juce::String::fromUTF8 (capture().name.c_str()));
    return e != nullptr && e->isUser() ? e : nullptr;
}

Patch VolcaMosProcessor::labelled (const Label& label) const
{
    auto p = capture();
    p.name = label.name.trim().toStdString();
    p.note = label.note.trim().toStdString();
    p.tags = label.tags;
    p.play = label.play;
    return p;
}

juce::String VolcaMosProcessor::saveAs (const Label& label)
{
    const auto p = labelled (label);
    if (const auto problem = library->save (p); problem.isNotEmpty())
        return problem;
    apply (p, false);
    return {};
}

juce::String VolcaMosProcessor::saveOver (const Library::Entry& old, const Label& label)
{
    const auto p = labelled (label);
    if (const auto problem = library->replace (old, p); problem.isNotEmpty())
        return problem;
    apply (p, false);
    return {};
}

void VolcaMosProcessor::remember()
{
    auto& before = past[index()];
    auto now = capture();
    if (before.empty() || before.back() != now)
        before.push_back (std::move (now));
    if (before.size() > 200)
        before.erase (before.begin());
    future[index()].clear();
    ++changes;
}

bool VolcaMosProcessor::travel (std::vector<Patch>& from, std::vector<Patch>& to)
{
    const auto now = capture();
    while (! from.empty())
    {
        const Patch there = from.back();
        from.pop_back();
        if (there == now)
            continue;
        to.push_back (now);
        apply (there, true);
        sendAll();
        if (listen() != Listen::off)
            play();
        return true;
    }
    ++changes;
    return false;
}

void VolcaMosProcessor::setListen (Listen l)
{
    listening.store (static_cast<int> (l));
    audition.setLoop (l == Listen::loop);
    if (l == Listen::off)
        audition.stop();
    ++changes;
}

void VolcaMosProcessor::play (const std::string& pattern)
{
    if (hostIsPlaying.load())
        return;
    audition.setLoop (listen() == Listen::loop);
    audition.start (findPattern (synth(), pattern));
}

void VolcaMosProcessor::finishListening()
{
    if (! audition.isActive())
    {
        audition.stop(); // it may have been asked for and not seen yet
        return;
    }
    audition.stop();
    for (int i = 0; i < 50 && audition.isActive(); ++i) // a host that no longer runs audio never answers
        juce::Thread::sleep (2);
}

void VolcaMosProcessor::getStateInformation (juce::MemoryBlock& block)
{
    juce::XmlElement xml ("VolcaMos");
    xml.setAttribute ("synth", info (synth()).id);
    xml.setAttribute ("chosen", synthChosen.load());
    xml.setAttribute ("listen", listening.load());
    for (const auto s : { Synth::keys, Synth::bass })
    {
        auto* sound = xml.createNewChildElement (info (s).id);
        sound->setAttribute ("channel", channel (s));
        sound->addTextElement (juce::String::fromUTF8 (capture (s).toText (true).c_str()));
    }
    copyXmlToBinary (xml, block);
}

void VolcaMosProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("VolcaMos"))
        return;
    for (const auto s : { Synth::keys, Synth::bass })
        if (const auto* sound = xml->getChildByName (info (s).id))
        {
            setChannel (s, sound->getIntAttribute ("channel", info (s).channel));
            if (const auto read = readPatch (sound->getAllSubText().toStdString()); read.patch && read.patch->synth == s)
                apply (*read.patch, true);
        }
    current.store (xml->getStringAttribute ("synth") == info (Synth::bass).id ? 1 : 0);
    synthChosen.store (xml->getBoolAttribute ("chosen", true));
    setListen (static_cast<Listen> (juce::jlimit (0, 2, xml->getIntAttribute ("listen", 1))));
    sendAll();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VolcaMosProcessor(); }
