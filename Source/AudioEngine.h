#pragma once
#include "ProjectModel.h"
#include <array>
#include <cstdint>

namespace tw
{

class AudioEngine
{
public:
    static constexpr int MaxVoices = 24;

    AudioEngine();

    void prepare (double sampleRate);
    void reset();

    void noteOn (int trackId, int midiPitch, float velocity01, VoicePreset preset, float trackGain, int autoReleaseSamples = 0);
    void noteOff (int trackId, int midiPitch);
    void allNotesOff();

    void renderBlock (float* left, float* right, int numSamples, float masterVolume);

private:
    enum class EnvStage : int { Off = 0, Attack, Decay, Sustain, Release };

    struct Voice
    {
        bool active = false;
        int trackId = -1;
        int pitch = 60;
        float vel = 0.8f;
        float trackGain = 0.8f;
        float panL = 0.707f;
        float panR = 0.707f;
        VoicePreset preset = VoicePreset::WarmEPiano;

        double phase = 0.0;
        double phase2 = 0.0;
        double phaseInc = 0.0;
        double phaseInc2 = 0.0;

        EnvStage stage = EnvStage::Off;
        float env = 0.0f;
        float filtEnv = 0.0f;
        float lp1 = 0.0f;
        float lp2 = 0.0f;

        uint64_t age = 0;
        int remainingAutoSamples = 0;
    };

    double sr = 48000.0;
    uint64_t voiceCounter = 0;
    std::array<Voice, MaxVoices> voices;

    int allocateVoice (int trackId, int pitch);
    static double midiToHz (int midiPitch);
};

} // namespace tw
