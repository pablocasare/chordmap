#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

ChordMapProcessor::ChordMapProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void ChordMapProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = std::max (8000.0, sampleRate);
    engine.prepare (currentSampleRate);
    activeSeqNotes.clear();
    wasPlaying = false;
}

void ChordMapProcessor::releaseResources()
{
    engine.reset();
    activeSeqNotes.clear();
}

bool ChordMapProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

tw::ProjectModel ChordMapProcessor::getModelSnapshot() const
{
    const juce::ScopedLock sl (modelLock);
    return model;
}

void ChordMapProcessor::setInternalPlaying (bool shouldPlay)
{
    internalPlaying.store (shouldPlay, std::memory_order_relaxed);
}

void ChordMapProcessor::rewindTransport()
{
    rewindRequested.store (true, std::memory_order_relaxed);
    playheadBeatAtomic.store (0.0, std::memory_order_relaxed);
}

void ChordMapProcessor::auditionPitch (int midiPitch, tw::VoicePreset preset, float durationSec)
{
    const juce::ScopedLock sl (auditionLock);
    pendingAuditions.push_back ({ { std::clamp (midiPitch, 24, 96) }, preset, durationSec, 0.80f });
}

void ChordMapProcessor::auditionChord (const tw::ChordSpec& chord, int inversion, float durationSec)
{
    auto pitches = tw::voiceChord (chord, inversion, {}, 57);
    const juce::ScopedLock sl (auditionLock);
    pendingAuditions.push_back ({ std::move (pitches), tw::VoicePreset::WarmEPiano, durationSec, 0.72f });
}

void ChordMapProcessor::flushActiveNotes (juce::MidiBuffer& midi, int sampleOffset)
{
    for (const auto& an : activeSeqNotes)
    {
        midi.addEvent (juce::MidiMessage::noteOff (an.channel, an.pitch), sampleOffset);
        engine.noteOff (an.trackId, an.pitch);
    }
    activeSeqNotes.clear();
}

void ChordMapProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    // Snapshot model safely
    tw::ProjectModel snap;
    {
        const juce::ScopedLock sl (modelLock);
        snap = model;
    }
    snap.applyGroove();   // swing is applied on the fly; the stored notes stay on the grid

    // Handle incoming live MIDI keyboard notes for preview
    for (const auto meta : midiMessages)
    {
        const auto msg = meta.getMessage();
        const auto* activeTr = snap.activeTrack();
        auto preset = activeTr ? activeTr->preset : tw::VoicePreset::WarmEPiano;
        if (msg.isNoteOn() && snap.builtInSound)
            engine.noteOn (998, msg.getNoteNumber(), msg.getFloatVelocity(), preset, 0.85f, 0);
        else if (msg.isNoteOff())
            engine.noteOff (998, msg.getNoteNumber());
    }

    // Handle pending UI audition requests
    {
        std::vector<AuditionReq> reqs;
        {
            const juce::ScopedLock sl (auditionLock);
            reqs.swap (pendingAuditions);
        }
        for (const auto& r : reqs)
        {
            int autoSamples = std::max (256, (int) (r.durationSec * currentSampleRate));
            for (int p : r.pitches)
                engine.noteOn (999, p, r.velocity, r.preset, 0.88f, autoSamples);
        }
    }

    if (rewindRequested.exchange (false, std::memory_order_relaxed))
    {
        internalBeat = 0.0;
        flushActiveNotes (midiMessages, 0);
    }

    // Determine transport state (Host sync vs Internal)
    bool hostPlaying = false;
    double hostBpm = snap.bpm;
    double hostPpq = internalBeat;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())
                if (*b >= 30.0 && *b <= 300.0)
                    hostBpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition())
                hostPpq = *ppq;
        }
    }

    const bool useHost = snap.syncToHost && hostPlaying;
    const bool isPlaying = useHost || internalPlaying.load (std::memory_order_relaxed);
    const double bpm = useHost ? hostBpm : snap.bpm;
    const double totalBeats = snap.totalBeats();
    const bool loop = loopingFlag.load (std::memory_order_relaxed);

    effectiveBpmAtomic.store (bpm, std::memory_order_relaxed);
    playingFlag.store (isPlaying, std::memory_order_relaxed);

    if (! isPlaying)
    {
        if (wasPlaying)
        {
            flushActiveNotes (midiMessages, 0);
            wasPlaying = false;
        }
    }
    else
    {
        wasPlaying = true;
        const double beatsPerSample = bpm / (60.0 * currentSampleRate);
        const double blockBeats = (double) numSamples * beatsPerSample;

        double startBeat = useHost ? std::fmod (std::max (0.0, hostPpq), totalBeats) : internalBeat;
        double endBeat = startBeat + blockBeats;

        auto triggerWindow = [&] (double winStart, double winEnd, int sampleBase)
        {
            // Release any active notes ending in this window
            for (auto it = activeSeqNotes.begin(); it != activeSeqNotes.end(); )
            {
                if (it->endBeat >= winStart && it->endBeat < winEnd)
                {
                    int offSample = std::clamp (sampleBase + (int) ((it->endBeat - winStart) / beatsPerSample), 0, numSamples - 1);
                    midiMessages.addEvent (juce::MidiMessage::noteOff (it->channel, it->pitch), offSample);
                    engine.noteOff (it->trackId, it->pitch);
                    it = activeSeqNotes.erase (it);
                }
                else
                {
                    ++it;
                }
            }

            // Trigger notes starting in this window
            for (int ti = 0; ti < (int) snap.tracks.size(); ++ti)
            {
                if (! snap.isTrackAudible (ti)) continue;
                const auto& tr = snap.tracks[(size_t) ti];
                const int ch = (ti % 16) + 1;

                for (const auto& n : tr.notes)
                {
                    if (n.startBeat >= winStart && n.startBeat < winEnd)
                    {
                        int onSample = std::clamp (sampleBase + (int) ((n.startBeat - winStart) / beatsPerSample), 0, numSamples - 1);
                        midiMessages.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) n.velocity), onSample);
                        if (snap.builtInSound)
                            engine.noteOn (tr.id, n.pitch, (float) n.velocity / 127.0f, tr.preset, tr.volume, 0);

                        double noteEnd = std::min (totalBeats - 0.002, n.startBeat + n.lengthBeats);
                        activeSeqNotes.push_back ({ tr.id, ch, n.pitch, noteEnd });
                    }
                }
            }
        };

        if (endBeat >= totalBeats)
        {
            double firstPart = totalBeats - startBeat;
            int splitSample = std::clamp ((int) (firstPart / beatsPerSample), 0, numSamples - 1);
            triggerWindow (startBeat, totalBeats, 0);
            flushActiveNotes (midiMessages, splitSample);

            if (loop)
            {
                double remainder = endBeat - totalBeats;
                triggerWindow (0.0, remainder, splitSample);
                internalBeat = remainder;
            }
            else
            {
                internalPlaying.store (false, std::memory_order_relaxed);
                internalBeat = 0.0;
            }
        }
        else
        {
            triggerWindow (startBeat, endBeat, 0);
            internalBeat = endBeat;
        }

        playheadBeatAtomic.store (useHost ? startBeat : internalBeat, std::memory_order_relaxed);
    }

    if (snap.builtInSound && buffer.getNumChannels() >= 2)
    {
        engine.renderBlock (buffer.getWritePointer (0),
                            buffer.getWritePointer (1),
                            numSamples,
                            snap.masterVolume);
    }
}

bool ChordMapProcessor::exportTrackMidi (int trackIndex, const juce::File& targetFile) const
{
    auto snap = getModelSnapshot();
    snap.applyGroove();          // exported MIDI carries the swing you hear
    targetFile.deleteFile();
    if (trackIndex < 0)
        return tw::writeAllTracksToMidiFile (snap, targetFile.getFullPathName().toStdString());
    return tw::writeTrackToMidiFile (snap, trackIndex, targetFile.getFullPathName().toStdString());
}

juce::String ChordMapProcessor::suggestedMidiFileName (int trackIndex) const
{
    auto snap = getModelSnapshot();
    juce::String key = juce::String (tw::pitchClassName (snap.keyRoot)).replace ("#", "s");
    juce::String bpmStr = juce::String (juce::roundToInt (snap.bpm)) + "bpm";
    if (trackIndex >= 0 && trackIndex < (int) snap.tracks.size())
    {
        juce::String tname = juce::String (snap.tracks[(size_t) trackIndex].name).replace (" ", "_");
        return "TokenWise_" + tname + "_" + key + "_" + bpmStr + ".mid";
    }
    return "TokenWise_AllTracks_" + key + "_" + bpmStr + ".mid";
}

void ChordMapProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto snap = getModelSnapshot();
    juce::ValueTree root ("TokenWiseChordMap");
    root.setProperty ("keyRoot", snap.keyRoot, nullptr);
    root.setProperty ("scaleType", (int) snap.scaleType, nullptr);
    root.setProperty ("bpm", snap.bpm, nullptr);
    root.setProperty ("numBars", snap.numBars, nullptr);
    root.setProperty ("quantizeBeats", snap.quantizeBeats, nullptr);
    root.setProperty ("syncToHost", snap.syncToHost, nullptr);
    root.setProperty ("builtInSound", snap.builtInSound, nullptr);
    root.setProperty ("masterVolume", snap.masterVolume, nullptr);
    root.setProperty ("activeTrackIndex", snap.activeTrackIndex, nullptr);
    root.setProperty ("chordStyle", (int) snap.chordStyle, nullptr);
    root.setProperty ("lockToKey", snap.lockToKey, nullptr);
    root.setProperty ("voicing", (int) snap.voicing, nullptr);
    root.setProperty ("swing", snap.swing, nullptr);
    root.setProperty ("bassStyle", snap.bassStyle, nullptr);
    root.setProperty ("bassFollow", snap.bassFollow, nullptr);

    juce::ValueTree progNode ("Progression");
    for (const auto& c : snap.progression)
    {
        juce::ValueTree slot ("Chord");
        slot.setProperty ("startBeat", c.startBeat, nullptr);
        slot.setProperty ("lengthBeats", c.lengthBeats, nullptr);
        slot.setProperty ("root", c.chord.root, nullptr);
        slot.setProperty ("quality", (int) c.chord.quality, nullptr);
        slot.setProperty ("inversion", c.inversion, nullptr);
        progNode.addChild (slot, -1, nullptr);
    }
    root.addChild (progNode, -1, nullptr);

    juce::ValueTree tracksNode ("Tracks");
    for (const auto& t : snap.tracks)
    {
        juce::ValueTree tn ("Track");
        tn.setProperty ("name", juce::String (t.name), nullptr);
        tn.setProperty ("colour", (int) t.colourARGB, nullptr);
        tn.setProperty ("muted", t.muted, nullptr);
        tn.setProperty ("solo", t.solo, nullptr);
        tn.setProperty ("volume", t.volume, nullptr);
        tn.setProperty ("preset", (int) t.preset, nullptr);
        tn.setProperty ("isChordTrack", t.isChordTrack, nullptr);

        for (const auto& n : t.notes)
        {
            juce::ValueTree nn ("Note");
            nn.setProperty ("pitch", n.pitch, nullptr);
            nn.setProperty ("startBeat", n.startBeat, nullptr);
            nn.setProperty ("lengthBeats", n.lengthBeats, nullptr);
            nn.setProperty ("velocity", n.velocity, nullptr);
            tn.addChild (nn, -1, nullptr);
        }
        tracksNode.addChild (tn, -1, nullptr);
    }
    root.addChild (tracksNode, -1, nullptr);

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void ChordMapProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (! xml) return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("TokenWiseChordMap")) return;

    modifyModel ([&] (tw::ProjectModel& m)
    {
        m.keyRoot = (int) root.getProperty ("keyRoot", 0);
        m.scaleType = static_cast<tw::ScaleType> ((int) root.getProperty ("scaleType", (int) tw::ScaleType::Lydian));
        m.bpm = (double) root.getProperty ("bpm", 124.0);
        m.numBars = (int) root.getProperty ("numBars", 4);
        m.quantizeBeats = (double) root.getProperty ("quantizeBeats", 0.25);
        m.syncToHost = (bool) root.getProperty ("syncToHost", true);
        m.builtInSound = (bool) root.getProperty ("builtInSound", true);
        m.masterVolume = (float) root.getProperty ("masterVolume", 0.85f);
        m.chordStyle = static_cast<tw::ChordStyle> ((int) root.getProperty ("chordStyle", 0));
        m.lockToKey = (bool) root.getProperty ("lockToKey", true);
        m.voicing = static_cast<tw::Voicing> ((int) root.getProperty ("voicing", 0));
        m.swing = (double) root.getProperty ("swing", 0.5);
        m.bassStyle = (int) root.getProperty ("bassStyle", -1);
        m.bassFollow = (bool) root.getProperty ("bassFollow", false);

        m.progression.clear();
        auto progNode = root.getChildWithName ("Progression");
        for (int i = 0; i < progNode.getNumChildren(); ++i)
        {
            auto s = progNode.getChild (i);
            tw::ChordSlot cs;
            cs.startBeat   = (double) s.getProperty ("startBeat", 0.0);
            cs.lengthBeats = (double) s.getProperty ("lengthBeats", 4.0);
            cs.chord.root  = (int) s.getProperty ("root", 0);
            cs.chord.quality = static_cast<tw::ChordQuality> ((int) s.getProperty ("quality", 0));
            cs.inversion   = (int) s.getProperty ("inversion", 0);
            m.progression.push_back (cs);
        }

        auto tracksNode = root.getChildWithName ("Tracks");
        if (tracksNode.getNumChildren() > 0)
        {
            m.tracks.clear();
            m.nextTrackId = 1;
            m.nextNoteId = 1;
            for (int i = 0; i < tracksNode.getNumChildren(); ++i)
            {
                auto tn = tracksNode.getChild (i);
                int idx = m.addTrack (tn.getProperty ("name", "Track").toString().toStdString(),
                                      (uint32_t) (int) tn.getProperty ("colour", (int) 0xff2dd4bf),
                                      static_cast<tw::VoicePreset> ((int) tn.getProperty ("preset", 0)),
                                      (bool) tn.getProperty ("isChordTrack", false));
                auto& tr = m.tracks[(size_t) idx];
                tr.muted = (bool) tn.getProperty ("muted", false);
                tr.solo = (bool) tn.getProperty ("solo", false);
                tr.volume = (float) tn.getProperty ("volume", 0.85f);

                for (int j = 0; j < tn.getNumChildren(); ++j)
                {
                    auto nn = tn.getChild (j);
                    m.addNote (idx,
                               (int) nn.getProperty ("pitch", 60),
                               (double) nn.getProperty ("startBeat", 0.0),
                               (double) nn.getProperty ("lengthBeats", 0.5),
                               (int) nn.getProperty ("velocity", 96));
                }
            }
        }
        m.activeTrackIndex = std::clamp ((int) root.getProperty ("activeTrackIndex", 1), 0, std::max (0, (int) m.tracks.size() - 1));
    });
}

juce::AudioProcessorEditor* ChordMapProcessor::createEditor()
{
    return new ChordMapEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChordMapProcessor();
}
