// Loads the built PocketKeys.vst3 exactly like a DAW would (VST3 scan -> instantiate -> process -> editor -> state),
// so we know the shipped binary works, not just the engine sources.  Usage: PKHostTest path/to/PocketKeys.vst3
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>

static int fails = 0;
static void check (bool ok, const juce::String& n, const juce::String& info = {})
{
    std::printf ("  %s  %s%s\n", ok ? "PASS" : "FAIL", n.toRawUTF8(), info.isEmpty() ? "" : ("  -- " + info).toRawUTF8());
    if (! ok) ++fails;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: PKHostTest PocketKeys.vst3\n"); return 2; }
    const juce::String path = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName();
    std::printf ("\nVST3 host test: %s\n", path.toRawUTF8());

    juce::VST3PluginFormat fmt;
    juce::OwnedArray<juce::PluginDescription> found;
    fmt.findAllTypesForFile (found, path);
    check (found.size() == 1, "VST3 scan finds one plugin", juce::String (found.size()));
    if (found.isEmpty()) return 1;
    auto& d = *found[0];
    check (d.isInstrument && d.name == "PocketKeys", "described as instrument 'PocketKeys'", d.name + " / " + d.category + " / " + d.manufacturerName);

    juce::String err;
    auto inst = fmt.createInstanceFromDescription (d, 48000, 512, err);
    check (inst != nullptr, "instantiates", err);
    if (! inst) return 1;

    inst->setPlayConfigDetails (0, 2, 48000, 512);
    inst->prepareToPlay (48000, 512);
    check (inst->getParameters().size() >= 7, "exposes automatable parameters", juce::String (inst->getParameters().size()));

    juce::AudioBuffer<float> buf (2, 512);
    float pk = 0;
    for (int b = 0; b < 60; ++b)
    {
        buf.clear(); juce::MidiBuffer m;
        if (b == 0) for (int n : { 48, 52, 55, 60 }) m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 110), 0);
        if (b == 40) for (int n : { 48, 52, 55, 60 }) m.addEvent (juce::MidiMessage::noteOff (1, n), 0);
        inst->processBlock (buf, m);
        pk = juce::jmax (pk, buf.getMagnitude (0, 512));
    }
    check (pk > 0.05f && pk < 1.0f, "plays a chord through the VST3 interface", "peak " + juce::String (pk, 3) + " (" + juce::String (juce::Decibels::gainToDecibels (pk), 1) + " dBFS)");

    juce::MemoryBlock st; inst->getStateInformation (st);
    check (st.getSize() > 50, "saves state", juce::String ((int) st.getSize()) + " bytes");
    inst->setStateInformation (st.getData(), (int) st.getSize());

    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
        check (ed != nullptr && ed->getWidth() > 300, "editor opens", ed ? juce::String (ed->getWidth()) + "x" + juce::String (ed->getHeight()) : "none");
        if (ed)
        {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto out = juce::File::getCurrentWorkingDirectory().getChildFile ("Tests/out/editor.png");
            out.getParentDirectory().createDirectory(); out.deleteFile();
            juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (img, os);
        }
    }
    inst->releaseResources();
    inst.reset();
    std::printf ("\n  %s\n\n", fails ? (juce::String (fails) + " FAILED").toRawUTF8() : "ALL PASSED");
    return fails ? 1 : 0;
}
