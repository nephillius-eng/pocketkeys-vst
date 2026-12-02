#include "PluginEditor.h"

namespace
{
const juce::Colour deck { 0xffe4e4df }, ink { 0xff1b1b1b }, lcdBg { 0xff111111 }, orange { 0xffff5a1f };
const juce::Colour knobCols[] = { juce::Colour (0xff2f6bdb), juce::Colour (0xff1aa564), juce::Colour (0xfff4f4f0),
                                  orange, juce::Colour (0xff8a8a85), juce::Colour (0xff8a8a85) };
const char* ids[] = { "attack", "release", "tone", "volume", "octave", "bend" };
const char* names[] = { "ATTACK", "RELEASE", "TONE", "VOLUME", "OCTAVE", "BEND" };
}

void PocketKeysEditor::Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6);
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    auto c = r.withSizeKeepingCentre (d, d);
    const float ang = a0 + pos * (a1 - a0);

    juce::Path track; track.addCentredArc (c.getCentreX(), c.getCentreY(), d / 2, d / 2, 0, a0, a1, true);
    g.setColour (juce::Colour (0xffc9c9c4)); g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val; val.addCentredArc (c.getCentreX(), c.getCentreY(), d / 2, d / 2, 0, a0, ang, true);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    g.setColour (col == juce::Colour (0xfff4f4f0) ? ink : col);
    g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    auto body = c.reduced (d * 0.16f);             // flat knob face
    g.setColour (col); g.fillEllipse (body);
    g.setColour (juce::Colours::black.withAlpha (0.15f)); g.drawEllipse (body, 1.0f);
    const float rr = body.getWidth() / 2;
    juce::Point<float> p0 (body.getCentreX() + std::sin (ang) * rr * 0.35f, body.getCentreY() - std::cos (ang) * rr * 0.35f),
                       p1 (body.getCentreX() + std::sin (ang) * rr * 0.85f, body.getCentreY() - std::cos (ang) * rr * 0.85f);
    g.setColour (col == juce::Colour (0xfff4f4f0) ? ink : juce::Colours::white);
    g.drawLine ({ p0, p1 }, 3.0f);
}

PocketKeysEditor::PocketKeysEditor (PocketKeysProcessor& p)
    : AudioProcessorEditor (p), proc (p), keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&look);

    // instruments grouped by category; item id = bank index + 1
    juce::StringArray cats;
    for (int i = 0; i < proc.bank->size(); ++i) cats.addIfNotAlreadyThere (proc.bank->info (i).category);
    for (auto& c : cats)
    {
        instBox.addSectionHeading (c);
        for (int i = 0; i < proc.bank->size(); ++i)
            if (proc.bank->info (i).category == c) instBox.addItem (proc.bank->info (i).name, i + 1);
    }
    instBox.onChange = [this] { const int id = instBox.getSelectedId(); if (id > 0 && id - 1 != proc.currentInstrumentIndex()) proc.selectInstrument (id - 1); };
    instBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xfff4f4f0));
    instBox.setColour (juce::ComboBox::textColourId, ink);
    instBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xffb9b9b3));
    instBox.setColour (juce::ComboBox::arrowColourId, ink);
    instBox.setSelectedId (proc.currentInstrumentIndex() + 1, juce::dontSendNotification);
    shownInst = proc.currentInstrumentIndex();
    addAndMakeVisible (instBox);

    for (int i = 0; i < 6; ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, knobCols[i]);
        k.slider.setColour (juce::Slider::textBoxTextColourId, ink);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.slider.setNumDecimalPlacesToDisplay (i < 2 ? 3 : 2);
        k.label.setText (names[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setColour (juce::Label::textColourId, ink);
        k.label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], k.slider);
        // readable values (set after the attachment, which installs the parameter's default formatter)
        k.slider.textFromValueFunction = [i] (double v) -> juce::String {
            switch (i) {
                case 0: case 1: return v < 1.0 ? juce::String (juce::roundToInt (v * 1000)) + " ms" : juce::String (v, 2) + " s";
                case 2: case 3: return juce::String (juce::roundToInt (v * 100)) + "%";
                case 4: { const int o = juce::roundToInt (v); return (o > 0 ? "+" : "") + juce::String (o); }
                default: return juce::String (juce::roundToInt (v)) + " st";
            } };
        k.slider.updateText();
        addAndMakeVisible (k.slider); addAndMakeVisible (k.label);
    }

    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (48);
    keyboard.setOctaveForMiddleC (5);   // FL Studio / phone naming: middle C = C5
    addAndMakeVisible (keyboard);

    setSize (760, 360);
    startTimerHz (15);
}

PocketKeysEditor::~PocketKeysEditor()
{
    setLookAndFeel (nullptr);
}

void PocketKeysEditor::timerCallback()
{
    const int idx = proc.currentInstrumentIndex();
    if (idx != shownInst) { shownInst = idx; instBox.setSelectedId (idx + 1, juce::dontSendNotification); }
    repaint (lcd);
}

void PocketKeysEditor::paint (juce::Graphics& g)
{
    g.fillAll (deck);
    g.setColour (lcdBg); g.fillRoundedRectangle (lcd.toFloat(), 8.0f);

    auto r = lcd.reduced (14, 10);
    const int idx = proc.currentInstrumentIndex();
    const bool ok = proc.bank->isValid();
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (orange); g.drawText ("POCKETKEYS", r.removeFromTop (18), juce::Justification::left);
    g.setColour (juce::Colour (0xfff3f3ef)); g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText (ok ? proc.bank->info (idx).name.toUpperCase() : "SAMPLES MISSING", r.removeFromTop (30), juce::Justification::left);
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (juce::Colour (0xff8d8d88));
    const juce::String st = ! ok ? proc.bank->error
                          : proc.currentInstrumentReady() ? (proc.bank->info (idx).category.toUpperCase() + "   " + juce::String (proc.activeVoices()) + " VOICES")
                                                          : "LOADING...";
    g.drawText (st, r.removeFromTop (18), juce::Justification::left);
    g.drawText ("FluidR3 GM by Frank Wen, CC BY 3.0", r.removeFromBottom (16), juce::Justification::left);
}

void PocketKeysEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    auto top = area.removeFromTop (190);
    lcd = top.removeFromLeft (290);
    top.removeFromLeft (12);
    instBox.setBounds (top.removeFromTop (28));
    top.removeFromTop (8);
    const int kw = top.getWidth() / 6;
    for (auto& k : knobs)
    {
        auto c = top.removeFromLeft (kw);
        k.label.setBounds (c.removeFromBottom (18));
        k.slider.setBounds (c);
    }
    area.removeFromTop (10);
    keyboard.setBounds (area);
}
