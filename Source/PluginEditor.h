#pragma once
#include "PluginProcessor.h"

/** Small original UI in the PocketKeys phone style: metal deck, black LCD, four coloured knobs. */
class PocketKeysEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PocketKeysEditor (PocketKeysProcessor&);
    ~PocketKeysEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };

    class Look : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    };

    PocketKeysProcessor& proc;
    Look look;
    juce::ComboBox instBox;
    Knob knobs[6];
    juce::MidiKeyboardComponent keyboard;
    juce::Rectangle<int> lcd;
    int shownInst = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocketKeysEditor)
};
