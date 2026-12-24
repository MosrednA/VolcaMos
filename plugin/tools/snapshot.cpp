// Pictures of the window without a host.
//
//   VolcaMos_snapshot out.png [step ...]
//
// Steps, in the order given:
//   --library folder    a Documents/VolcaMos to read instead of an empty one; comes first
//   --scale 2           the size of the picture
//   --synth bass        the other volca
//   --preset name       loads a sound
//   --done              the synth stands as this sound wants it
//   --chip Dark         a tag, or Hands off, Favourites, Yours
//   --tags              opens the tags
//   --nolist            slides the list of sounds away
//   --folded 0.5        half way there
//   --tag name          puts a tag of the user's own on this sound
//   --newtag            asks for the name of a new one
//   --search word
//   --star              makes this sound a favourite
//   --roll, --vary
//   --new               an empty sound
//   --keep name         saves the present sound as one of the user's
//   --save              opens the save sheet
//   --scene 3           puts the present sound in that scene, or chooses it when it has one
//   --heard             while the pattern plays
//   --silent            lets the pattern run out
//   --set keys.cutoff=90
//   --hint octave       the line at the bottom, as with the mouse over that control
//   --prints 408x214    instead of the window: the picture of every sound of this volca, ten in a row; small sizes as in the list

#include "../ui/Editor.h"
#include "../ui/Print.h"

#include <cstdio>

namespace
{
juce::Image printSheet (const Library& library, volca::Synth synth, int w, int h)
{
    constexpr int across = 10, gap = 4;
    std::vector<const volca::Patch*> sounds;
    for (const auto& e : library.entries())
        if (e.patch.synth == synth)
            sounds.push_back (&e.patch);
    const int rows = (static_cast<int> (sounds.size()) + across - 1) / across;
    juce::Image sheet (juce::Image::RGB, across * (w + gap), rows * (h + gap), true);
    juce::Graphics g (sheet);
    for (int i = 0; i < static_cast<int> (sounds.size()); ++i)
        drawPrint (g, juce::Rectangle<int> (i % across * (w + gap), i / across * (h + gap), w, h).toFloat(), *sounds[static_cast<size_t> (i)], w > 100, false);
    return sheet;
}
} // namespace

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const juce::StringArray args (argv + 1, argc - 1);
    if (args.isEmpty())
        return 1;
    const juce::TemporaryFile place;
    Library::useRoot (args[1] == "--library" ? juce::File::getCurrentWorkingDirectory().getChildFile (args[2]) : place.getFile().getSiblingFile (place.getFile().getFileNameWithoutExtension() + "_volcamos"));

    VolcaMosProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> audio (2, 512);
    const auto run = [&] (int blocks) { for (int i = 0; i < blocks; ++i) { juce::MidiBuffer midi; plugin.processBlock (audio, midi); } };
    float scale = 1.0f;
    juce::Image prints;
    const auto fail = [] (const juce::String& s) { std::fprintf (stderr, "%s\n", s.toRawUTF8()); return 1; };
    {
        Editor editor (plugin);
        for (int i = args[1] == "--library" ? 3 : 1; i < args.size(); ++i)
        {
            const auto a = args[i];
            if (a == "--scale") scale = args[++i].getFloatValue();
            else if (a == "--synth") plugin.setSynth (args[++i] == "bass" ? volca::Synth::bass : volca::Synth::keys);
            else if (a == "--preset")
            {
                const auto* e = plugin.library->find (plugin.synth(), args[++i]);
                if (e == nullptr)
                    return fail ("No sound " + args[i]);
                plugin.load (volca::Patch (e->patch));
            }
            else if (a == "--done")
                for (int h = 0; h < static_cast<int> (volca::info (plugin.synth()).hands.size()); ++h)
                    plugin.library->setHandNow (plugin.synth(), h, plugin.capture().hand[static_cast<size_t> (h)]);
            else if (a == "--chip") editor.panel.browser.toggleChip (args[++i]);
            else if (a == "--tags") editor.panel.browser.showTags (true);
            else if (a == "--nolist") editor.panel.showList (false);
            else if (a == "--folded") editor.panel.setFolded (args[++i].getFloatValue());
            else if (a == "--tag")
            {
                auto name = args[++i];
                if (const auto problem = plugin.library->addTag (name); problem.isNotEmpty())
                    return fail (problem);
                auto names = plugin.library->ownTagsOf (plugin.capture());
                names.add (name);
                plugin.library->setOwnTags (plugin.capture(), names);
            }
            else if (a == "--newtag") editor.panel.browser.newTag (std::nullopt);
            else if (a == "--search") editor.panel.browser.setSearch (args[++i]);
            else if (a == "--star") plugin.library->toggleFavourite (plugin.capture());
            else if (a == "--roll") plugin.roll();
            else if (a == "--vary") plugin.vary();
            else if (a == "--new") plugin.startNew();
            else if (a == "--keep") { const auto p = plugin.capture(); plugin.saveAs ({ args[++i], juce::String::fromUTF8 (p.note.c_str()), p.tags, p.play }); }
            else if (a == "--save") editor.panel.sheet.open();
            else if (a == "--scene") { const int n = juce::jlimit (1, numScenes, args[++i].getIntValue()); plugin.sceneSound (n) ? plugin.chooseScene (n) : plugin.keepScene (n); }
            else if (a == "--heard") { plugin.play(); run (10); }
            else if (a == "--silent") { plugin.stopListening(); run (4); }
            else if (a == "--set")
            {
                const auto id = args[++i].upToFirstOccurrenceOf ("=", false, false);
                for (auto* p : plugin.getParameters())
                    if (auto* mine = dynamic_cast<Parameter*> (p); mine != nullptr && mine->paramID == id)
                        mine->set (args[i].fromFirstOccurrenceOf ("=", false, false).getIntValue());
            }
            else if (a == "--hint")
            {
                const int c = volca::info (plugin.synth()).findControl (args[++i].toStdString());
                if (c < 0)
                    return fail ("No control " + args[i]);
                const auto& control = plugin.param (plugin.synth(), c).info;
                static_cast<Host&> (editor.panel).hint (control.name, control.help);
            }
            else if (a == "--prints")
            {
                const auto size = juce::StringArray::fromTokens (args[++i], "x", {});
                if (size.size() != 2 || size[0].getIntValue() < 8 || size[1].getIntValue() < 8)
                    return fail ("A size like 408x214");
                prints = printSheet (*plugin.library, plugin.synth(), size[0].getIntValue(), size[1].getIntValue());
            }
            else return fail ("Unknown step " + a);
            editor.panel.refresh();
        }
        run (1);
        editor.panel.refresh();
        const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (args[0]);
        out.getParentDirectory().createDirectory();
        out.deleteFile();
        juce::FileOutputStream stream (out);
        if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (prints.isValid() ? prints : editor.createComponentSnapshot (editor.getLocalBounds(), false, scale), stream))
            return fail ("Cannot write " + out.getFullPathName());
        plugin.stopListening();
        run (2);
    }
    return 0;
}
