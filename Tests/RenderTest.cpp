// Offline regression test for the PocketKeys plugin engine. Builds the real processor (no DAW needed),
// renders audio and checks loading, pitch, levels, sustain/release, voice stealing and state save/restore.
// Writes Tests/out/demo.wav for a listening check.  Run:  build/PKRenderTest_artefacts/Release/PKRenderTest
#include "../Source/PluginProcessor.h"
#include <cstdio>

static int fails = 0;
static void check (bool ok, const juce::String& name, const juce::String& info = {})
{
    std::printf ("  %s  %s%s\n", ok ? "PASS" : "FAIL", name.toRawUTF8(), info.isEmpty() ? "" : ("  -- " + info).toRawUTF8());
    if (! ok) ++fails;
}

struct Ev { int at; juce::MidiMessage m; };

static juce::AudioBuffer<float> render (PocketKeysProcessor& p, double sr, double seconds, std::vector<Ev> evs, int bs = 512)
{
    const int total = (int) (seconds * sr);
    juce::AudioBuffer<float> out (2, total), blk (2, bs);
    for (int pos = 0; pos < total; pos += bs)
    {
        const int n = juce::jmin (bs, total - pos);
        juce::AudioBuffer<float> b (blk.getArrayOfWritePointers(), 2, n);
        juce::MidiBuffer midi;
        for (auto& e : evs) if (e.at >= pos && e.at < pos + n) midi.addEvent (e.m, e.at - pos);
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, b, c, 0, n);
    }
    return out;
}

static float peak (const juce::AudioBuffer<float>& b, int s0 = 0, int s1 = -1)
{
    if (s1 < 0) s1 = b.getNumSamples();
    float m = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = s0; i < s1; ++i) { const float x = b.getSample (c, i); if (! std::isfinite (x)) return 99.0f; m = juce::jmax (m, std::abs (x)); }
    return m;
}

static double pitchOf (const juce::AudioBuffer<float>& b, double sr, int s0, int len)
{
    const float* x = b.getReadPointer (0) + s0;
    int best = 0; double bestV = -1e30;
    for (int lag = (int) (sr / 1200); lag < (int) (sr / 50); ++lag)
    {
        double acc = 0; for (int i = 0; i < len; ++i) acc += x[i] * x[i + lag];
        if (acc > bestV) { bestV = acc; best = lag; }
    }
    // refine: prefer the first strong peak (avoid octave errors)
    for (int div = 4; div >= 2; --div)
    {
        const int l2 = best / div; if (l2 < (int) (sr / 1200)) continue;
        double a = 0; for (int i = 0; i < len; ++i) a += x[i] * x[i + l2];
        if (a > 0.85 * bestV) { best = l2; break; }
    }
    auto ac = [&] (int l) { double a = 0; for (int i = 0; i < len; ++i) a += x[i] * x[i + l]; return a; };
    const double y0 = ac (best - 1), y1 = ac (best), y2 = ac (best + 1), den = y0 - 2 * y1 + y2;   // parabolic sub-sample peak
    return sr / (best + (den != 0 ? 0.5 * (y0 - y2) / den : 0.0));
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000;
    std::printf ("\nPocketKeys plugin engine test (%.0f Hz)\n", sr);

    PocketKeysProcessor p;
    p.setPlayConfigDetails (0, 2, sr, 512);
    p.prepareToPlay (sr, 512);
    auto& bank = *p.bank;
    check (bank.isValid() && bank.size() == 59, "sample bank parsed", juce::String (bank.size()) + " instruments " + bank.error);

    // 1. every instrument decodes and plays clean
    juce::StringArray bad; double tLoad = 0; float maxPk = 0;
    for (int i = 0; i < bank.size(); ++i)
    {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        p.selectInstrument (i);
        auto* in = bank.loadNow (i);
        tLoad += juce::Time::getMillisecondCounterHiRes() - t0;
        p.reset();
        auto out = render (p, sr, 0.6, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100) } });
        const float pk = peak (out); maxPk = juce::jmax (maxPk, pk);
        if (in == nullptr || pk < 0.003f || pk >= 1.0f) bad.add (bank.info (i).id + "=" + juce::String (pk, 4));
    }
    check (bad.isEmpty(), "all 59 instruments load and sound", bad.isEmpty() ? ("max peak " + juce::String (maxPk, 3) + ", decode " + juce::String (tLoad / 1000.0, 2) + " s total") : bad.joinIntoString (" "));

    // 2. tuning (resampled zones must land on equal temperament)
    p.selectInstrument (bank.indexOf ("acoustic_grand_piano")); bank.loadNow (bank.indexOf ("acoustic_grand_piano")); p.reset();
    // The engine must reproduce the source recording's own pitch, transposed by equal-tempered steps.
    // (FluidR3's piano zones are themselves 10-20 cents off ET -- that is the recording, same on the phone.)
    auto* piano = bank.get (bank.indexOf ("acoustic_grand_piano"));
    for (int note : { 69, 57, 62, 48 })
    {
        p.reset();
        auto out = render (p, sr, 0.8, { { 0, juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) } });
        const double f = pitchOf (out, sr, (int) (0.15 * sr), (int) (0.25 * sr));
        const auto* z = piano->nearest (note);
        const double src = pitchOf (z->audio, z->sampleRate, (int) (0.15 * z->sampleRate), (int) (0.25 * z->sampleRate));
        const double want = src * std::pow (2.0, (note - z->key) / 12.0);
        const double err = 1200.0 * std::log2 (f / want), et = 1200.0 * std::log2 (f / (440.0 * std::pow (2.0, (note - 69) / 12.0)));
        check (std::abs (err) < 3.0, "piano note " + juce::String (note) + " pitch == source zone " + juce::String (z->key) + " transposed",
               juce::String (f, 2) + " Hz, engine error " + juce::String (err, 2) + " cents (vs ET " + juce::String (et, 1) + ")");
    }

    // 3. onset latency (encoder padding trimmed)
    {
        p.reset();
        auto out = render (p, sr, 0.1, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 110) } });
        const float pk = peak (out); int first = -1;
        for (int i = 0; i < out.getNumSamples(); ++i) if (std::abs (out.getSample (0, i)) > pk * 0.01f) { first = i; break; }
        check (first >= 0 && first < (int) (0.005 * sr), "note onset under 5 ms (-40 dB point)", juce::String (first * 1000.0 / sr, 2) + " ms");
    }

    // 4. headroom: 10-note chord at full velocity
    {
        p.reset(); std::vector<Ev> ev; for (int n : { 36, 43, 48, 52, 55, 60, 64, 67, 72, 76 }) ev.push_back ({ 0, juce::MidiMessage::noteOn (1, n, (juce::uint8) 127) });
        auto out = render (p, sr, 1.0, ev);
        const float pk = peak (out);
        check (pk < 1.0f, "10-note chord vel 127 does not clip", "peak " + juce::String (pk, 3));
    }

    // 5. sustain pedal + release
    {
        p.reset();
        auto out = render (p, sr, 1.2, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100) },
                                         { 4800, juce::MidiMessage::controllerEvent (1, 64, 127) },
                                         { 9600, juce::MidiMessage::noteOff (1, 60) } });
        check (peak (out, (int) (1.0 * sr), (int) (1.2 * sr)) > 0.002f && p.activeVoices() == 1, "sustain pedal holds the note", "voices " + juce::String (p.activeVoices()));
        auto tail = render (p, sr, 1.0, { { 0, juce::MidiMessage::controllerEvent (1, 64, 0) } });
        check (p.activeVoices() == 0 && peak (tail, (int) (0.8 * sr)) < 1.0e-4f, "pedal up releases (0.35 s default)", "voices " + juce::String (p.activeVoices()));
    }

    // 6. voice stealing never exceeds the pool
    {
        p.reset(); std::vector<Ev> ev; for (int i = 0; i < 48; ++i) ev.push_back ({ i * 10, juce::MidiMessage::noteOn (1, 30 + i, (juce::uint8) 90) });
        auto out = render (p, sr, 0.3, ev);
        check (p.activeVoices() <= pk::SamplerEngine::maxVoices && peak (out) < 1.5f, "48 notes -> voice stealing stays bounded", juce::String (p.activeVoices()) + " voices");
        render (p, sr, 0.05, { { 0, juce::MidiMessage::allNotesOff (1) } });
        render (p, sr, 0.3, {});
        check (p.activeVoices() == 0, "all-notes-off (CC123) clears voices");
    }

    // 7. state save / restore by instrument id
    {
        p.selectInstrument (bank.indexOf ("acoustic_guitar_nylon"));
        p.apvts.getParameter ("attack")->setValueNotifyingHost (p.apvts.getParameter ("attack")->convertTo0to1 (0.25f));
        juce::MemoryBlock mb; p.getStateInformation (mb);
        PocketKeysProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool ok = bank.info (q.currentInstrumentIndex()).id == "acoustic_guitar_nylon"
                     && std::abs (q.apvts.getRawParameterValue ("attack")->load() - 0.25f) < 0.01f && q.currentInstrumentReady();
        check (ok, "state save/restore (DAW project reload)", bank.info (q.currentInstrumentIndex()).id);
        juce::MemoryBlock junk ("garbage", 7); q.setStateInformation (junk.getData(), (int) junk.getSize());
        check (bank.info (q.currentInstrumentIndex()).id == "acoustic_guitar_nylon", "corrupt state is ignored safely");
    }

    // 8. demo for listening
    {
        p.selectInstrument (bank.indexOf ("acoustic_grand_piano")); p.apvts.getParameter ("attack")->setValueNotifyingHost (0.0f); p.reset();
        std::vector<Ev> ev; const int chords[4][4] = { { 48, 55, 60, 64 }, { 45, 52, 57, 60 }, { 41, 48, 53, 57 }, { 43, 50, 55, 59 } };
        for (int c = 0; c < 4; ++c) for (int n : chords[c]) { ev.push_back ({ (int) (c * 1.2 * sr), juce::MidiMessage::noteOn (1, n, (juce::uint8) 96) }); ev.push_back ({ (int) ((c * 1.2 + 1.1) * sr), juce::MidiMessage::noteOff (1, n) }); }
        auto out = render (p, sr, 5.5, ev);
        auto dir = juce::File::getCurrentWorkingDirectory().getChildFile ("Tests/out"); dir.createDirectory();
        auto f = dir.getChildFile ("demo.wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0)))
            w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        check (f.existsAsFile(), "demo render written", f.getFullPathName());
    }

    // 9. editor renders (snapshot for review)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = juce::File::getCurrentWorkingDirectory().getChildFile ("Tests/out/editor_ui.png"); f.deleteFile();
        { juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); }
        check (f.getSize() > 2000, "editor renders", f.getFullPathName());
    }

    std::printf ("\n  %s\n\n", fails ? (juce::String (fails) + " FAILED").toRawUTF8() : "ALL PASSED");
    return fails ? 1 : 0;
}
