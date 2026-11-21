// SCENE FX: ten build-up / break-down effects driven by one big knob and two sub parameters.
// Knob fully left = dry. What the knob and SUB PARAMETER 1 / 2 do changes per effect, following
// the unit's table (see sceneControlNames).
#pragma once

#include "Dsp.h"
#include "Params.h"

namespace ss
{
struct SceneControlNames { const char* knob; const char* sub1; const char* sub2; };
SceneControlNames sceneControlNames (SceneType);

class SceneFx
{
public:
    void prepare (double fs);
    void reset();
    // Once per block. beatSamples = samples per beat at the current tempo; beat = current beat position.
    void set (SceneType type, double amount, double sub1, double sub2, double beatSamples);
    // inL/inR = the FX-source signal. Adds NOISE regardless of source. In-place.
    void process (double& l, double& r, double beat);

private:
    double fs = 48000;
    SceneType type = SceneType::Off, pending = SceneType::Off;
    double target = 0;
    double sub1 = 0.625, sub2 = 0.5, beatSamples = 24000;
    Smoother amt, time, mix;   // mix = fade between effects when the type changes

    // shared parts
    DelayLine echoL, echoR;
    Svf preL, preR, echoFiltL, echoFiltR, noiseFilt, noiseFilt2, revLp[2], revHp[2], darkL, darkR;
    PitchShifter psL, psR;
    Reverb reverb;
    Noise noise;
    double crushHoldL = 0, crushHoldR = 0, crushCount = 0;
    double fbL = 0, fbR = 0;
};
} // namespace ss
