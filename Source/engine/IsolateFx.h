// ISOLATE FX: the signal is split into LOW / MID / HI and each band's knob drives the selected
// effect. Knob centre = no effect; left and right are two different effects:
//   ISOLATOR   kill  <-> boost (+6 dB)
//   CUT/ADD    LOW: cut the bass but keep the kick's punch, MID: high-pass, HI: low-pass
//              <-> a tempo echo on that band (further right = shorter: 1, 1/2, 1/4, 1/8 beat)
//   TRANS/ROLL tempo gate (transformer)  <-> beat roll of that band
//   GATE/DRIVE noise gate (threshold rises)  <-> saturation drive
#pragma once

#include "Dsp.h"
#include "Params.h"
#include <array>

namespace ss
{
constexpr double kIsoLowHz = 250.0, kIsoHighHz = 3000.0;

// Beat division the band knobs pick for ADD, TRANS and ROLL: further from centre = shorter.
double isolateDivision (double knobMagnitude);

class IsolateFx
{
public:
    void prepare (double fs);
    void reset();
    void set (IsolateMode mode, const std::array<double, 3>& bands, double beatSamples);
    void process (double& l, double& r, double beat);

private:
    struct Band
    {
        Smoother knob, gate, rollMix, chop;
        DelayLine echo[2];
        Svf filt[2];
        Follower fast, slow, env;
        std::vector<float> cap[2];
        long long rollN = 0;
        bool rolling = false;
        double gateGain = 1;
    };
    double processBand (Band&, int bandIndex, int ch, double x, double k);
    void tickBandControl (Band&, int bandIndex, double k, double mono);

    double fs = 48000, beatSamples = 24000;
    IsolateMode mode = IsolateMode::Off, pending = IsolateMode::Off;
    std::array<double, 3> target { 0, 0, 0 };
    Smoother fade;
    LR4 x1[2], x2[2], comp[2];
    std::array<Band, 3> bands;
    // per-sample control values shared by both channels
    std::array<double, 3> kickKeep { 0, 0, 0 };
};
} // namespace ss
