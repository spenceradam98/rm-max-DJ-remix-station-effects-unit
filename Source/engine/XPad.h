// X-PAD FX: four drum sounds (KICK, SNARE, CLAP, HI HAT) and ROLL. A drum button plays its sound
// at once and selects it; touching the X-PAD strip repeats the selected sound at the strip's beat
// value (1/8 .. 2/1), or with ROLL selected loops the incoming track. HOLD keeps the effect running
// after you let go. OVERDUB records pad hits into a 4-beat loop; in overdub, HOLD (MUTE) + pad mutes
// that sound and the DELETE action erases it. PITCH retunes the sounds, X-PAD LEVEL sets their level
// (with ROLL, the balance of loop against track).
#pragma once

#include "Dsp.h"
#include "Params.h"
#include "Tempo.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace ss
{
// A user sample loaded with BANK: mono or stereo float data at its own rate.
struct Sample
{
    std::vector<float> l, r;
    double rate = 48000;
    bool empty() const { return l.empty(); }
};

constexpr int kOverdubSteps = 16;   // 4 beats of 1/16 notes
constexpr int kMaxVoices = 12;

class XPad
{
public:
    void prepare (double fs);
    void reset();

    // Once per block.
    void set (const Params& p);
    // Swap in a user sample for a drum (audio thread; pass nullptr to go back to the built-in sound).
    void setSample (int drum, std::shared_ptr<const Sample> s) { samples[(size_t) drum] = std::move (s); }
    bool hasSample (int drum) const { return samples[(size_t) drum] != nullptr; }

    // Button events (audio thread, before process).
    void hit (int drum, const Tempo&);        // KICK/SNARE/CLAP/HI HAT pressed
    void toggleOverdub (const Tempo&);
    void deleteSound (int drum);              // OVERDUB (DELETE) + pad
    bool overdubOn() const { return overdub; }
    uint16_t overdubPattern (int drum) const { return pattern[(size_t) drum]; }
    bool muted (int drum) const { return mutes[(size_t) drum]; }
    int overdubStep() const { return odStep; }
    bool active() const { return effectOn; }   // strip effect running (touch or hold)

    // Per sample. `track` is the incoming signal (for ROLL), replaced in place while rolling.
    // Returns the drum output in dl/dr.
    void process (const Tempo&, double& trackL, double& trackR, double& dl, double& dr);

private:
    struct Voice
    {
        int drum = -1;
        double t = 0, pos = 0, ph = 0, ph2 = 0, gain = 1, ratio = 1;
        Svf f1, f2;
        Noise n;
    };
    void trigger (int drum, double gain = 1.0);
    double renderVoice (Voice&, double& right);
    void recordHit (int drum, const Tempo&);

    double fs = 48000;
    Params p;
    std::array<Voice, kMaxVoices> voices;
    std::array<std::shared_ptr<const Sample>, kNumDrums> samples;
    int nextVoice = 0;

    // strip / hold
    bool effectOn = false, latched = false;
    double gridOrigin = 0, lastBeat = 0;   // beat where the strip was touched (unquantized repeats start here)
    // roll
    std::vector<float> rollCap[2];
    long long rollN = 0;
    bool rolling = false;
    Smoother rollMix;
    // overdub
    bool overdub = false;
    std::array<uint16_t, kNumDrums> pattern {};
    std::array<bool, kNumDrums> mutes {};
    int odStep = -1, skipStep = -1;
    double odOrigin = 0;
};
} // namespace ss
