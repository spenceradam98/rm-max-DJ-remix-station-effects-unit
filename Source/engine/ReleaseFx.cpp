#include "ReleaseFx.h"

namespace ss
{
const char* releaseName (ReleaseType t)
{
    switch (t)
    {
        case ReleaseType::VinylBrake: return "VINYL BRAKE";
        case ReleaseType::Echo:       return "ECHO";
        case ReleaseType::BackSpin:   return "BACK SPIN";
    }
    return "";
}

namespace { constexpr double kEngage = 0.04, kRelease = 0.02; }

void ReleaseFx::prepare (double sampleRate)
{
    fs = sampleRate;
    histL.prepare ((int) (fs * 12.0));
    histR.prepare ((int) (fs * 12.0));
    echoL.prepare ((int) (fs * 4.0));
    echoR.prepare ((int) (fs * 4.0));
    leverSm.prepare (fs, 8);
    dryGain.prepare (fs, 4);
    wetGain.prepare (fs, 4);
    reset();
}

void ReleaseFx::reset()
{
    histL.reset(); histR.reset(); echoL.reset(); echoR.reset();
    toneL.reset(); toneR.reset();
    leverSm.reset (0); dryGain.reset (1); wetGain.reset (0);
    isEngaged = false;
    readDelay = 1; speed = 1; spinT = 0;
}

void ReleaseFx::set (ReleaseType t, double lv, double bs)
{
    type = t;
    lever = clamp01 (lv);
    beatSamples = std::max (bs, 100.0);
}

void ReleaseFx::process (double& l, double& r)
{
    const double lv = leverSm.next (lever);
    const double xl = l, xr = r;

    if (! isEngaged && lv > kEngage)
    {
        isEngaged = true;
        activeType = type;
        readDelay = 1;
        speed = 1;
        spinT = 0;
        dryGain.a = std::exp (-1.0 / (fs * 0.004));   // cut the dry fast
    }
    else if (isEngaged && lv < kRelease)
    {
        isEngaged = false;
        ++releases;
        dryGain.a = std::exp (-1.0 / (fs * 0.12));    // fade the track back in
    }

    double wl = 0, wr = 0;
    // ---- echo: always fed while idle so it has the last beat ready; the feed stops when engaged
    {
        const double d = beatSamples * 0.5;
        const double el = echoL.read (d), er = echoR.read (d);
        const double fb = isEngaged && activeType == ReleaseType::Echo ? 0.5 + 0.35 * lv : 0.45;
        const bool feed = ! (isEngaged && activeType == ReleaseType::Echo);
        echoL.push (softClip ((feed ? xl : 0.0) + el * fb));
        echoR.push (softClip ((feed ? xr : 0.0) + er * fb));
        if (activeType == ReleaseType::Echo) { wl = el; wr = er; }
    }

    // ---- brake / spin read the recent history at a varying speed
    histL.push (xl);
    histR.push (xr);
    if (isEngaged && activeType != ReleaseType::Echo)
    {
        double target;
        if (activeType == ReleaseType::VinylBrake) target = 1.0 - lv;   // fully pulled = stopped
        else
        {
            // spin backwards fast, then run down; a longer pull spins for longer
            spinT += 1.0 / fs;
            const double len = 0.25 + 1.5 * lv;
            target = -3.0 * std::exp (-spinT / (len * 0.5)) * (spinT < len * 2.5 ? 1.0 : 0.0);
        }
        speed += (target - speed) * (1.0 - std::exp (-1.0 / (fs * 0.06)));   // platter inertia
        // the head moves at `speed` while the history moves at 1
        readDelay += 1.0 - speed;
        readDelay = std::min (std::max (readDelay, 1.0), (double) histL.size() - 8.0);
        const double tone = expMap (clamp01 (std::abs (speed)), 400, 18000);
        toneL.set (fs, tone, 0.7); toneR.set (fs, tone, 0.7);
        toneL.tick (histL.read (readDelay)); toneR.tick (histR.read (readDelay));
        const double lvl = std::min (1.0, std::abs (speed) * 4.0);
        wl = toneL.lp * lvl;
        wr = toneR.lp * lvl;
    }

    const double dg = dryGain.next (isEngaged ? 0.0 : 1.0);
    // echo tails keep ringing a little after release; brake/spin stop with the lever
    const double wgTarget = isEngaged ? 1.0 : (activeType == ReleaseType::Echo ? 1.0 : 0.0);
    const double wg = wetGain.next (wgTarget);
    const bool wetHeard = isEngaged || activeType == ReleaseType::Echo;
    l = xl * dg + (wetHeard ? wl * wg * (isEngaged ? 1.0 : (1.0 - dg)) : 0.0);
    r = xr * dg + (wetHeard ? wr * wg * (isEngaged ? 1.0 : (1.0 - dg)) : 0.0);
}
} // namespace ss
