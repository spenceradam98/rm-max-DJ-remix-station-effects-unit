// RELEASE FX: a lever with three effects. Pulling the lever cuts the dry signal and plays the
// effect; how far it is pulled shapes the effect. Letting it go fades the track back in, and the
// engine reports a release so the panel switches off the SCENE, ISOLATE and X-PAD effects.
//   VINYL BRAKE  the record slows down (further = slower, fully pulled = stopped)
//   ECHO         the track stops feeding an echo that keeps repeating (further = longer tail)
//   BACK SPIN    the record is spun backwards and runs down (further = longer spin)
#pragma once

#include "Dsp.h"
#include "Params.h"

namespace ss
{
class ReleaseFx
{
public:
    void prepare (double fs);
    void reset();
    void set (ReleaseType type, double lever, double beatSamples);
    void process (double& l, double& r);

    bool engaged() const { return isEngaged; }
    // Counts lever returns; the plugin watches it to clear the other effects.
    int releaseCount() const { return releases; }

private:
    double fs = 48000, beatSamples = 24000;
    ReleaseType type = ReleaseType::VinylBrake, activeType = ReleaseType::VinylBrake;
    double lever = 0;
    Smoother leverSm, dryGain, wetGain;
    bool isEngaged = false;
    int releases = 0;

    DelayLine histL, histR;   // recent audio, read back by the brake and the spin
    double readDelay = 1;     // how far behind live the playback head is
    double speed = 1, spinT = 0;
    DelayLine echoL, echoR;
    Svf toneL, toneR;
};
} // namespace ss
