#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "AudioEngine.h"
#include "MidiExporter.h"
#include "ProjectModel.h"
#include <atomic>
#include <vector>

class ChordMapProcessor : public juce::AudioProcessor
{
public:
    ChordMapProcessor();
    ~ChordMapProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TokenWise ChordMap"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Thread-safe model access for UI
    tw::ProjectModel getModelSnapshot() const;
    template <typename Fn>
    void modifyModel (Fn&& fn)
    {
        const juce::ScopedLock sl (modelLock);
        fn (model);
        modelVersion.fetch_add (1, std::memory_order_release);
    }

    uint32_t getModelVersion() const noexcept { return modelVersion.load (std::memory_order_acquire); }

    // Transport controls
    void setInternalPlaying (bool shouldPlay);
    bool isPlayingNow() const noexcept { return playingFlag.load (std::memory_order_relaxed); }
    void rewindTransport();
    void setLooping (bool shouldLoop) noexcept { loopingFlag.store (shouldLoop, std::memory_order_relaxed); }
    bool isLooping() const noexcept { return loopingFlag.load (std::memory_order_relaxed); }
    double getPlayheadBeat() const noexcept { return playheadBeatAtomic.load (std::memory_order_relaxed); }
    double getEffectiveBpm() const noexcept { return effectiveBpmAtomic.load (std::memory_order_relaxed); }

    // Immediate UI auditioning (piano keys, chord lane, bubble palette)
    void auditionPitch (int midiPitch, tw::VoicePreset preset, float durationSec = 0.45f);
    void auditionChord (const tw::ChordSpec& chord, int inversion = 0, float durationSec = 0.95f);

    // MIDI export helper for Drag-to-DAW tiles
    bool exportTrackMidi (int trackIndex, const juce::File& targetFile) const;
    juce::String suggestedMidiFileName (int trackIndex) const;

private:
    struct AuditionReq
    {
        std::vector<int> pitches;
        tw::VoicePreset preset = tw::VoicePreset::WarmEPiano;
        float durationSec = 0.5f;
        float velocity = 0.78f;
    };

    struct ActiveSeqNote
    {
        int trackId = 0;
        int channel = 1;
        int pitch = 60;
        double endBeat = 0.0;
    };

    mutable juce::CriticalSection modelLock;
    tw::ProjectModel model;
    std::atomic<uint32_t> modelVersion { 1 };

    juce::CriticalSection auditionLock;
    std::vector<AuditionReq> pendingAuditions;

    tw::AudioEngine engine;
    double currentSampleRate = 48000.0;

    std::atomic<bool> internalPlaying { false };
    std::atomic<bool> playingFlag { false };
    std::atomic<bool> loopingFlag { true };
    std::atomic<bool> rewindRequested { false };
    std::atomic<double> playheadBeatAtomic { 0.0 };
    std::atomic<double> effectiveBpmAtomic { 124.0 };

    double internalBeat = 0.0;
    bool wasPlaying = false;
    std::vector<ActiveSeqNote> activeSeqNotes;

    void flushActiveNotes (juce::MidiBuffer& midi, int sampleOffset);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordMapProcessor)
};
