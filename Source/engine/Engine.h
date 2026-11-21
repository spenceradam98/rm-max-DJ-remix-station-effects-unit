// Scene Station engine: routes the input and the X-PAD through ISOLATE -> SCENE -> RELEASE FX,
// following the FX SOURCE buttons, with the BPM clock driving every tempo-synced part.
// Plain C++17, no JUCE, so it can be unit tested.
#pragma once

#include "Dsp.h"
#include "IsolateFx.h"
#include "Params.h"
#include "ReleaseFx.h"
#include "SceneFx.h"
#include "Tempo.h"
#include "XPad.h"
#include <array>
#include <atomic>

namespace ss
{
enum class EventType { Tap, Hit, Overdub, Delete, Nudge };
struct Event { EventType type = EventType::Tap; int arg = 0; };

// Values the UI reads (written by the audio thread).
struct Status
{
    std::atomic<float> bpm { 120 }, tappedBpm { 120 }, beat { 0 };
    std::atomic<int> bpmSource { 0 };          // 0 auto, 1 tap, 2 host
    std::atomic<bool> autoFailed { false };
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
    std::atomic<bool> xpadActive { false }, overdubOn { false }, releaseEngaged { false };
    std::atomic<int> overdubStep { -1 }, releaseCount { 0 }, muteMask { 0 };
    std::array<std::atomic<int>, kNumDrums> pattern {};
    std::array<std::atomic<int>, kNumDrums> hitFlash {};   // counts hits, for pad lights
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setParams (const Params& p) { params = p; }
    const Params& getParams() const { return params; }

    // Button events from the audio thread (MIDI) or after draining the UI queue.
    // `nowSeconds` is used for TAP timing.
    void handleEvent (const Event&, double nowSeconds);
    void setSample (int drum, std::shared_ptr<const Sample> s) { xpad.setSample (drum, std::move (s)); }

    // in/out may alias. Channels beyond 2 are left untouched / cleared by the caller.
    void process (const float* const* in, int numIn, float* const* out, int numOut, int numSamples, const HostInfo& host);

    const Status& getStatus() const { return status; }
    const Tempo& getTempo() const { return tempo; }
    double getSampleRate() const { return fs; }

private:
    double fs = 48000;
    Params params;
    Tempo tempo;
    SceneFx scene;
    IsolateFx isolate;
    XPad xpad;
    ReleaseFx release;
    Smoother inGain, outGain, srcIn, srcX;
    Status status;
    float inPeakHold = 0, outPeakHold = 0;
};
} // namespace ss
