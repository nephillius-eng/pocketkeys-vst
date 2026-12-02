#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "SampleBank.h"
#include "SamplerEngine.h"

/** PocketKeys instrument plugin: the phone app's sampled instruments inside a desktop DAW (VST3). */
class PocketKeysProcessor : public juce::AudioProcessor
{
public:
    PocketKeysProcessor();
    ~PocketKeysProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.allNotesOff (true); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PocketKeys"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- used by the editor and the tests
    int currentInstrumentIndex() const noexcept;
    void selectInstrument (int index);
    bool currentInstrumentReady() const noexcept { return bank->get (currentInstrumentIndex()) != nullptr; }
    int activeVoices() const noexcept { return voicesShown.load(); }

    juce::SharedResourcePointer<pk::SampleBank> bank;   // must be declared before apvts (parameter names come from it)
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout (const pk::SampleBank&);

    pk::SamplerEngine engine;
    std::atomic<float>* pInst = nullptr;
    std::atomic<float>* pAttack = nullptr;
    std::atomic<float>* pRelease = nullptr;
    std::atomic<float>* pTone = nullptr;
    std::atomic<float>* pVolume = nullptr;
    std::atomic<float>* pOctave = nullptr;
    std::atomic<float>* pBend = nullptr;
    std::atomic<int> voicesShown { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocketKeysProcessor)
};
