#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File outDir (argc > 1 ? argv[1] : "qa");
    outDir.createDirectory();

    ChordMapProcessor proc;
    const double sr = 48000.0;
    const int block = 256;
    proc.prepareToPlay (sr, block);
    proc.setInternalPlaying (true);

    // 1. Run 2 bars of audio + MIDI and verify outputs
    const int totalSamples = (int) (8.0 * 60.0 / 124.0 * sr);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    int midiNoteOns = 0;
    float maxPeak = 0.0f;

    for (int pos = 0; pos < totalSamples; pos += block)
    {
        midi.clear();
        proc.processBlock (buf, midi);
        for (const auto m : midi)
            if (m.getMessage().isNoteOn()) ++midiNoteOns;
        maxPeak = std::max (maxPeak, buf.getMagnitude (0, block));
    }

    std::printf ("Audio/MIDI QA: peak=%.3f, midiNoteOns=%d, playheadBeat=%.2f\n",
                 maxPeak, midiNoteOns, proc.getPlayheadBeat());

    if (maxPeak < 0.05f || maxPeak > 0.95f || midiNoteOns < 10)
    {
        std::printf ("FAIL: Audio/MIDI QA thresholds not met!\n");
        return 1;
    }

    // 2. Export MIDI files and verify JUCE MidiFile::readFrom parses them cleanly
    for (int ti = -1; ti < 4; ++ti)
    {
        auto f = outDir.getChildFile (proc.suggestedMidiFileName (ti));
        bool wrote = proc.exportTrackMidi (ti, f);
        juce::MidiFile mf;
        juce::FileInputStream is (f);
        bool parsed = wrote && is.openedOk() && mf.readFrom (is);
        int events = 0;
        for (int k = 0; k < mf.getNumTracks(); ++k)
            events += mf.getTrack (k)->getNumEvents();
        std::printf ("MIDI QA [%s]: wrote=%d parsed=%d tracks=%d events=%d\n",
                     f.getFileName().toRawUTF8(), (int) wrote, (int) parsed, mf.getNumTracks(), events);
        if (! parsed || events < 4)
        {
            std::printf ("FAIL: MIDI export verification failed for track %d\n", ti);
            return 2;
        }
    }

    // 3. Render high-res UI screenshots
    std::unique_ptr<ChordMapEditor> ed (dynamic_cast<ChordMapEditor*> (proc.createEditor()));
    if (! ed)
    {
        std::printf ("FAIL: Could not create editor\n");
        return 3;
    }

    ed->setSize (1240, 780);
    ed->forceRefreshUI();

    auto saveShot = [&] (const char* name) -> bool
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile (name);
        f.deleteFile();
        juce::FileOutputStream os (f);
        bool ok = os.openedOk() && juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("Screenshot %s (%dx%d): %s\n", name, img.getWidth(), img.getHeight(), ok ? "OK" : "FAIL");
        return ok;
    };

    // Shot 1: Main Piano Roll + Chord Lane (Ostinato active)
    ed->selectTrackForQA (1);
    ed->setBubblePaletteVisible (false);
    ed->forceRefreshUI();
    if (! saveShot ("01_main_piano_roll.png")) return 4;

    // Shot 2: Find Matching Chords Bubble Palette Overlay
    ed->setBubblePaletteVisible (true);
    ed->forceRefreshUI();
    if (! saveShot ("02_bubble_palette.png")) return 5;

    // Shot 3: Bass Track View (showing lower octave + root/in-harmony bands + ghost notes)
    ed->setBubblePaletteVisible (false);
    ed->selectTrackForQA (2);
    ed->forceRefreshUI();
    if (! saveShot ("03_bass_track_view.png")) return 6;

    // Shot 4: a new empty track shows the "click to draw" hint
    ed->addEmptyTrackForQA();
    ed->forceRefreshUI();
    if (! saveShot ("04_empty_track_hint.png")) return 7;

    std::printf ("ALL QA PASSED!\n");
    return 0;
}
