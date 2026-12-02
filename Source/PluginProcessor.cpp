#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout PocketKeysProcessor::makeLayout (const pk::SampleBank& b)
{
    juce::StringArray names;
    for (int i = 0; i < b.size(); ++i) names.add (b.info (i).name);
    if (names.isEmpty()) names.add ("(no samples)");
    const int piano = juce::jmax (0, b.indexOf ("acoustic_grand_piano"));

    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "inst", 1 }, "Instrument", names, piano));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "attack", 1 }, "Attack", NormalisableRange<float> (0.001f, 2.0f, 0.0f, 0.3f), 0.002f, AudioParameterFloatAttributes().withLabel ("s")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release", NormalisableRange<float> (0.01f, 5.0f, 0.0f, 0.35f), 0.35f, AudioParameterFloatAttributes().withLabel ("s")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, "Tone", NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (0.0f, 1.0f), 0.85f));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "octave", 1 }, "Octave", -3, 3, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "bend", 1 }, "Bend range", 1, 12, 2, AudioParameterIntAttributes().withLabel ("st")));
    return l;
}

PocketKeysProcessor::PocketKeysProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PocketKeys", makeLayout (*bank))
{
    pInst = apvts.getRawParameterValue ("inst");
    pAttack = apvts.getRawParameterValue ("attack");
    pRelease = apvts.getRawParameterValue ("release");
    pTone = apvts.getRawParameterValue ("tone");
    pVolume = apvts.getRawParameterValue ("volume");
    pOctave = apvts.getRawParameterValue ("octave");
    pBend = apvts.getRawParameterValue ("bend");
    bank->loadNow (currentInstrumentIndex());   // default sound ready before the first block
}

int PocketKeysProcessor::currentInstrumentIndex() const noexcept
{
    return juce::jlimit (0, juce::jmax (0, bank->size() - 1), (int) std::lround (pInst->load()));
}

void PocketKeysProcessor::selectInstrument (int index)
{
    if (auto* p = apvts.getParameter ("inst"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
    bank->request (index);
}

bool PocketKeysProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void PocketKeysProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void PocketKeysProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    // instrument switch: use it once decoded, keep playing the previous one meanwhile
    const int idx = currentInstrumentIndex();
    if (auto* inst = bank->get (idx)) engine.setInstrument (inst);
    else bank->request (idx);

    pk::EngineParams p;
    p.attack = pAttack->load(); p.release = pRelease->load(); p.tone = pTone->load();
    p.volume = pVolume->load(); p.octave = (int) std::lround (pOctave->load()); p.bendRange = (int) std::lround (pBend->load());
    engine.setParams (p);
    engine.render (buffer, midi);
    voicesShown.store (engine.activeVoices());
}

juce::AudioProcessorEditor* PocketKeysProcessor::createEditor()
{
    return new PocketKeysEditor (*this);
}

void PocketKeysProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    const int idx = currentInstrumentIndex();
    if (idx < bank->size()) state.setProperty ("instId", bank->info (idx).id, nullptr);   // stable across library changes
    state.setProperty ("format", 1, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void PocketKeysProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;   // unknown/corrupt state: keep current settings
    auto tree = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (tree);
    const int byId = bank->indexOf (tree.getProperty ("instId").toString());
    if (byId >= 0)
        if (auto* p = apvts.getParameter ("inst")) p->setValueNotifyingHost (p->convertTo0to1 ((float) byId));
    bank->loadNow (currentInstrumentIndex());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PocketKeysProcessor();
}
