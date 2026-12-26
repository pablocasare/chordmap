#include "AudioEngine.h"
#include <algorithm>
#include <cmath>

namespace tw
{
namespace
{
constexpr double kTwoPi = 6.28318530717958647692;

inline float softTri (double ph) noexcept
{
    double t = ph / kTwoPi;
    t -= std::floor (t);
    return (float) (4.0 * std::abs (t - 0.5) - 1.0);
}

inline float softSaw (double ph) noexcept
{
    double t = ph / kTwoPi;
    t -= std::floor (t);
    // Gentle band-limited-ish parabolic saw
    float s = (float) (2.0 * t - 1.0);
    return s - 0.25f * s * s * s;
}
} // namespace

AudioEngine::AudioEngine() = default;

void AudioEngine::prepare (double sampleRate)
{
    sr = std::max (8000.0, sampleRate);
    reset();
}

void AudioEngine::reset()
{
    for (auto& v : voices)
        v = Voice {};
}

double AudioEngine::midiToHz (int midiPitch)
{
    return 440.0 * std::pow (2.0, ((double) midiPitch - 69.0) / 12.0);
}

int AudioEngine::allocateVoice (int trackId, int pitch)
{
    // Retrigger same voice if already active on same track & pitch
    for (int i = 0; i < MaxVoices; ++i)
        if (voices[(size_t) i].active && voices[(size_t) i].trackId == trackId && voices[(size_t) i].pitch == pitch)
            return i;

    for (int i = 0; i < MaxVoices; ++i)
        if (! voices[(size_t) i].active)
            return i;

    // Steal oldest releasing voice, or oldest active voice
    int stealIdx = 0;
    uint64_t oldestAge = UINT64_MAX;
    bool foundReleasing = false;
    for (int i = 0; i < MaxVoices; ++i)
    {
        const auto& v = voices[(size_t) i];
        bool isRel = (v.stage == EnvStage::Release);
        if (isRel && ! foundReleasing)
        {
            foundReleasing = true;
            oldestAge = v.age;
            stealIdx = i;
        }
        else if (isRel == foundReleasing && v.age < oldestAge)
        {
            oldestAge = v.age;
            stealIdx = i;
        }
    }
    return stealIdx;
}

void AudioEngine::noteOn (int trackId, int midiPitch, float velocity01, VoicePreset preset, float trackGain, int autoReleaseSamples)
{
    int idx = allocateVoice (trackId, midiPitch);
    auto& v = voices[(size_t) idx];

    double hz = midiToHz (midiPitch);
    double detune = (preset == VoicePreset::SmoothLead) ? 1.0035
                  : (preset == VoicePreset::WarmEPiano) ? 1.0018
                  : (preset == VoicePreset::Pluck)      ? 1.0022
                  : 1.0;

    v.active = true;
    v.trackId = trackId;
    v.pitch = midiPitch;
    v.vel = std::clamp (velocity01, 0.05f, 1.0f);
    v.trackGain = std::clamp (trackGain, 0.0f, 1.2f);
    v.preset = preset;
    v.phase = 0.0;
    v.phase2 = 0.0;
    v.phaseInc = kTwoPi * hz / sr;
    v.phaseInc2 = kTwoPi * (hz * detune) / sr;
    v.stage = EnvStage::Attack;
    v.env = std::min (v.env, 0.02f); // smooth retrigger without click
    v.filtEnv = 1.0f;
    v.lp1 = 0.0f;
    v.lp2 = 0.0f;
    v.age = ++voiceCounter;
    v.remainingAutoSamples = autoReleaseSamples;

    // Subtle stereo spread by pitch (bass stays centered)
    float pan = (preset == VoicePreset::WarmSubBass)
                ? 0.0f
                : std::clamp (((float) midiPitch - 60.0f) / 36.0f, -0.35f, 0.35f);
    float angle = (pan + 1.0f) * 0.785398163f; // 0..pi/2
    v.panL = std::cos (angle);
    v.panR = std::sin (angle);
}

void AudioEngine::noteOff (int trackId, int midiPitch)
{
    for (auto& v : voices)
    {
        if (v.active && v.trackId == trackId && v.pitch == midiPitch && v.stage != EnvStage::Release)
            v.stage = EnvStage::Release;
    }
}

void AudioEngine::allNotesOff()
{
    for (auto& v : voices)
        if (v.active)
            v.stage = EnvStage::Release;
}

void AudioEngine::renderBlock (float* left, float* right, int numSamples, float masterVolume)
{
    std::fill (left, left + numSamples, 0.0f);
    std::fill (right, right + numSamples, 0.0f);

    if (masterVolume <= 0.0001f)
        return;

    const float invSr = (float) (1.0 / sr);

    for (auto& v : voices)
    {
        if (! v.active) continue;

        float atkRate = 1.0f, decRate = 1.0f, susLvl = 0.5f, relRate = 1.0f;
        float baseCut = 1800.0f, envCut = 1200.0f, filtDec = 6.0f, presetTrim = 0.24f;

        switch (v.preset)
        {
            case VoicePreset::WarmEPiano:
                atkRate = invSr / 0.008f;
                decRate = invSr / 0.55f;
                susLvl  = 0.42f;
                relRate = invSr / 0.32f;
                baseCut = 1400.0f;
                envCut  = 1600.0f;
                filtDec = 4.5f;
                presetTrim = 0.20f;
                break;

            case VoicePreset::Pluck:
                atkRate = invSr / 0.003f;
                decRate = invSr / 0.22f;
                susLvl  = 0.14f;
                relRate = invSr / 0.14f;
                baseCut = 620.0f;
                envCut  = 2800.0f;
                filtDec = 11.0f;
                presetTrim = 0.23f;
                break;

            case VoicePreset::WarmSubBass:
                atkRate = invSr / 0.005f;
                decRate = invSr / 0.18f;
                susLvl  = 0.72f;
                relRate = invSr / 0.08f;
                baseCut = 260.0f;
                envCut  = 180.0f;
                filtDec = 8.0f;
                presetTrim = 0.26f;
                break;

            case VoicePreset::SmoothLead:
            default:
                atkRate = invSr / 0.014f;
                decRate = invSr / 0.28f;
                susLvl  = 0.62f;
                relRate = invSr / 0.22f;
                baseCut = 1350.0f;
                envCut  = 1100.0f;
                filtDec = 5.0f;
                presetTrim = 0.20f;
                break;
        }

        const float filtDecayMul = std::exp (-filtDec * invSr);
        const float voiceGain = v.vel * v.trackGain * presetTrim;

        for (int i = 0; i < numSamples; ++i)
        {
            if (v.remainingAutoSamples > 0)
            {
                if (--v.remainingAutoSamples == 0 && v.stage != EnvStage::Release)
                    v.stage = EnvStage::Release;
            }

            switch (v.stage)
            {
                case EnvStage::Attack:
                    v.env += atkRate;
                    if (v.env >= 1.0f) { v.env = 1.0f; v.stage = EnvStage::Decay; }
                    break;
                case EnvStage::Decay:
                    v.env -= decRate * (1.0f - susLvl);
                    if (v.env <= susLvl) { v.env = susLvl; v.stage = EnvStage::Sustain; }
                    break;
                case EnvStage::Sustain:
                    break;
                case EnvStage::Release:
                    v.env -= relRate;
                    if (v.env <= 0.0005f) { v.env = 0.0f; v.active = false; v.stage = EnvStage::Off; }
                    break;
                case EnvStage::Off:
                    v.active = false;
                    break;
            }

            if (! v.active) break;

            float osc = 0.0f;
            switch (v.preset)
            {
                case VoicePreset::WarmEPiano:
                {
                    float s1 = (float) std::sin (v.phase);
                    float s2 = (float) std::sin (v.phase2);
                    float bell = (float) std::sin (v.phase * 2.0) * 0.28f * v.filtEnv
                               + (float) std::sin (v.phase * 3.0) * 0.10f * v.filtEnv;
                    osc = 0.52f * s1 + 0.36f * s2 + bell;
                    break;
                }
                case VoicePreset::Pluck:
                {
                    float t1 = softTri (v.phase);
                    float sw = softSaw (v.phase2);
                    osc = 0.58f * t1 + 0.42f * sw;
                    break;
                }
                case VoicePreset::WarmSubBass:
                {
                    float sub = (float) std::sin (v.phase);
                    float warm2 = (float) std::sin (v.phase * 2.0) * 0.18f;
                    osc = sub + warm2;
                    break;
                }
                case VoicePreset::SmoothLead:
                default:
                {
                    float t1 = softTri (v.phase);
                    float t2 = softTri (v.phase2);
                    float sw = softSaw (v.phase) * 0.22f;
                    osc = 0.48f * t1 + 0.44f * t2 + sw;
                    break;
                }
            }

            v.phase += v.phaseInc;
            if (v.phase >= kTwoPi) v.phase -= kTwoPi;
            v.phase2 += v.phaseInc2;
            if (v.phase2 >= kTwoPi) v.phase2 -= kTwoPi;

            // Gentle 2-pole low-pass filter
            float cutoff = std::clamp (baseCut + envCut * v.filtEnv, 90.0f, (float) (sr * 0.42));
            float coeff = 1.0f - std::exp ((float) (-kTwoPi * cutoff * invSr));
            v.lp1 += coeff * (osc - v.lp1);
            v.lp2 += coeff * (v.lp1 - v.lp2);
            v.filtEnv *= filtDecayMul;

            float out = v.lp2 * v.env * voiceGain;
            left[i]  += out * v.panL;
            right[i] += out * v.panR;
        }
    }

    // Master gain + gentle soft limiter
    for (int i = 0; i < numSamples; ++i)
    {
        left[i]  = std::tanh (left[i]  * masterVolume * 1.15f) * 0.88f;
        right[i] = std::tanh (right[i] * masterVolume * 1.15f) * 0.88f;
    }
}

} // namespace tw
