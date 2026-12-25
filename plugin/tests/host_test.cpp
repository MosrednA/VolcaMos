// Loads the built VST3 the way a DAW does and reads the MIDI that comes out.
#include <juce_audio_utils/juce_audio_utils.h>

#include <iostream>

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2)
        return 2;
    int failures = 0;
    const auto check = [&] (bool good, const char* what) { std::cout << (good ? "ok    " : "FAIL  ") << what << "\n"; failures += good ? 0 : 1; };

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    // The binary sits in Contents/x86_64-win (Windows) or Contents/MacOS (macOS); the bundle is the .vst3 folder above it.
    auto bundle = juce::File (juce::String (argv[1])).getParentDirectory();
    while (! bundle.hasFileExtension ("vst3") && bundle != bundle.getParentDirectory())
        bundle = bundle.getParentDirectory();
    format.findAllTypesForFile (found, bundle.getFullPathName());
    check (found.size() == 1, "one plugin in the bundle");
    if (found.isEmpty())
        return 1;
    juce::String error;
    const auto plugin = format.createInstanceFromDescription (*found[0], 48000.0, 256, error);
    check (plugin != nullptr, "opens");
    if (plugin == nullptr)
        return 1;
    plugin->prepareToPlay (48000.0, 256);

    juce::AudioBuffer<float> audio (2, 256);
    const auto run = [&] (juce::MidiBuffer& midi) { for (int i = 0; i < 256; ++i) { audio.setSample (0, i, 0.25f); audio.setSample (1, i, -0.5f); } plugin->processBlock (audio, midi); };
    int whole = 0;
    for (int i = 0; i < 20; ++i)
    {
        juce::MidiBuffer first;
        run (first);
        for (const auto m : first)
            whole += m.getMessage().isController() && m.getMessage().getChannel() == 2;
    }
    check (whole == 16, "a new instance sends all 16 controls of the volca keys");
    check (plugin->getParameters().size() >= 28, "every control is a host parameter");

    for (auto* p : plugin->getParameters())
        if (p->getName (64) == "Keys VCF Cutoff")
            p->setValue (100.0f / 127.0f);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (2, 60, static_cast<juce::uint8> (99)), 17);
    midi.addEvent (juce::MidiMessage::controllerEvent (2, 1, 33), 40);
    run (midi);
    int cutoff = 0, notes = 0, wheel = 0;
    for (const auto m : midi)
    {
        const auto e = m.getMessage();
        std::cout << "      " << m.samplePosition << "  " << e.getDescription() << "\n";
        cutoff += e.isControllerOfType (44) && e.getControllerValue() == 100 && e.getChannel() == 2;
        notes += e.isNoteOn() && e.getNoteNumber() == 60 && m.samplePosition == 17;
        wheel += e.isControllerOfType (1) && e.getControllerValue() == 33;
    }
    check (cutoff == 1, "the knob comes out as CC 44 on channel 2");
    check (notes == 1, "a note passes through once, in its place");
    check (wheel == 1, "a controller passes through");
    juce::StringArray names;
    for (auto* p : plugin->getParameters())
        names.add (p->getName (64));
    check (names.indexOf ("Scene") == 28, "Scene comes after the controls of both volcas");
    check (juce::exactlyEqual (audio.getSample (0, 100), 0.25f) && juce::exactlyEqual (audio.getSample (1, 100), -0.5f), "audio passes through");
    plugin->releaseResources();
    return failures == 0 ? 0 : 1;
}
