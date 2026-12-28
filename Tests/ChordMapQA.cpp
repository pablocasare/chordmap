#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File outDir (argc > 1 ? argv[1] : "qa");
    outDir.createDirectory();

    ChordMapProcessor proc;
    proc.modifyModel ([] (tw::ProjectModel& m) { m.loadDefaultStarter(); });   // audio/MIDI checks run on the demo loop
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

    // Shot 1: what a new instance looks like (blank)
    proc.modifyModel ([] (tw::ProjectModel& m) { m.loadBlank(); });
    ed->forceRefreshUI();
    if (! saveShot ("01_blank_start.png")) return 4;

    // Shot 2: blank + suggestions open (no notes yet: chords of the key + starter ideas)
    ed->setSuggestVisible (true, 0);
    ed->forceRefreshUI();
    if (! saveShot ("02_suggest_blank.png")) return 5;

    // Shot 3: a starter idea, Stabs rhythm, chords track
    proc.modifyModel ([] (tw::ProjectModel& m) { m.applyProgressionIdea (0); m.chordStyle = tw::ChordStyle::Stabs; m.rebuildChordsTrack(); m.activeTrackIndex = 0; });
    ed->setSuggestVisible (false);
    ed->forceRefreshUI();
    if (! saveShot ("03_chords_stabs.png")) return 6;

    // Shot 4: bass generated from chords, bass track
    proc.modifyModel ([] (tw::ProjectModel& m) { m.generateBass (tw::BassStyle::Offbeat); });
    ed->selectTrackForQA (2);
    ed->forceRefreshUI();
    if (! saveShot ("04_bass_offbeat.png")) return 7;

    // Shot 5: a hook written over the chords, melody track
    proc.modifyModel ([] (tw::ProjectModel& m) { m.activeTrackIndex = 1; m.generateHook (tw::HookStyle::Groove, 11); });
    ed->selectTrackForQA (1);
    ed->forceRefreshUI();
    if (! saveShot ("05_hook_melody.png")) return 9;

    // Shot 6: demo with suggestions based on notes
    ed->loadDemoForQA();
    ed->selectTrackForQA (1);
    ed->setSuggestVisible (true, 1);
    ed->forceRefreshUI();
    if (! saveShot ("06_suggest_from_notes.png")) return 8;

    std::printf ("ALL QA PASSED!\n");
    return 0;
}
