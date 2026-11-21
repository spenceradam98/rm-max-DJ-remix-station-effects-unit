#include "Engine.h"

namespace ss
{
void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    tempo.prepare (fs);
    scene.prepare (fs);
    isolate.prepare (fs);
    xpad.prepare (fs);
    release.prepare (fs);
    for (auto* s : { &inGain, &outGain }) s->prepare (fs, 20);
    for (auto* s : { &srcIn, &srcX }) s->prepare (fs, 5);
    reset();
}

void Engine::reset()
{
    tempo.reset(); scene.reset(); isolate.reset(); xpad.reset(); release.reset();
    inGain.reset (1); outGain.reset (1);
    srcIn.reset (params.srcInput ? 1 : 0);
    srcX.reset (params.srcXPad ? 1 : 0);
    inPeakHold = outPeakHold = 0;
}

void Engine::handleEvent (const Event& e, double now)
{
    switch (e.type)
    {
        case EventType::Tap:     tempo.tap (now); status.tappedBpm.store ((float) tempo.tappedBpm()); break;
        case EventType::Hit:
            xpad.set (params);
            xpad.hit (e.arg, tempo);
            if (e.arg >= 0 && e.arg < kNumDrums) status.hitFlash[(size_t) e.arg].fetch_add (1);
            break;
        case EventType::Overdub: xpad.set (params); xpad.toggleOverdub (tempo); break;
        case EventType::Delete:  xpad.deleteSound (e.arg); break;
        case EventType::Nudge:   tempo.setNudge (e.arg); break;
    }
}

void Engine::process (const float* const* in, int numIn, float* const* out, int numOut, int n, const HostInfo& host)
{
    const auto& p = params;
    tempo.beginBlock (host, p.bpmMode == BpmMode::Tap ? 1 : 0, p.tapBpm, p.followHost);
    const double spb = tempo.samplesPerBeat();
    scene.set (p.scene, p.sceneAmount, p.sub1, p.sub2, spb);
    isolate.set (p.isolate, p.bands, spb);
    xpad.set (p);
    release.set (p.release, p.lever, spb);

    // CONNECTION: MASTER level is 14 dB hotter than SEND/RETURN; pad it in and restore it out so the
    // effects see the same working level either way.
    const double conn = p.masterConnection ? dbToGain (-14.0) : 1.0;
    const double gi = dbToGain (p.inputDb) * conn, go = dbToGain (p.outputDb) / conn;
    float inPk = 0, outPk = 0;

    for (int i = 0; i < n; ++i)
    {
        double l = numIn > 0 ? in[0][i] : 0.0;
        double r = numIn > 1 ? in[1][i] : l;
        const double ig = inGain.next (gi);
        l *= ig; r *= ig;
        inPk = std::max (inPk, (float) std::max (std::abs (l), std::abs (r)));

        tempo.tick (0.5 * (l + r));
        const double beat = tempo.beat();

        // X-PAD: ROLL works on the track; drums come out separately
        double tl = l, tr = r, dl = 0, dr = 0;
        xpad.process (tempo, tl, tr, dl, dr);

        // FX SOURCE routing (smoothed so switching sources never clicks)
        const double si = srcIn.next (p.srcInput ? 1.0 : 0.0), sx = srcX.next (p.srcXPad ? 1.0 : 0.0);
        double cl = tl * si + dl * sx, cr = tr * si + dr * sx;
        const double bl = tl * (1 - si) + dl * (1 - sx), br = tr * (1 - si) + dr * (1 - sx);

        isolate.process (cl, cr, beat);
        scene.process (cl, cr, beat);   // NOISE is added here even with both sources off
        release.process (cl, cr);

        const double og = outGain.next (go);
        const double yl = (cl + bl) * og, yr = (cr + br) * og;
        outPk = std::max (outPk, (float) std::max (std::abs (yl), std::abs (yr)));
        if (numOut > 0) out[0][i] = (float) yl;
        if (numOut > 1) out[1][i] = (float) yr;
    }

    // meters: peak with a falling hold
    const float fall = (float) std::exp (-(double) n / (fs * 0.3));
    inPeakHold = std::max (inPk, inPeakHold * fall);
    outPeakHold = std::max (outPk, outPeakHold * fall);
    status.inPeak.store (inPeakHold);
    status.outPeak.store (outPeakHold);
    status.bpm.store ((float) tempo.bpm());
    status.beat.store ((float) tempo.beat());
    status.bpmSource.store (tempo.source());
    status.autoFailed.store (tempo.autoFailed());
    status.tappedBpm.store ((float) tempo.tappedBpm());
    status.xpadActive.store (xpad.active());
    status.overdubOn.store (xpad.overdubOn());
    status.overdubStep.store (xpad.overdubStep());
    int mm = 0;
    for (int d = 0; d < kNumDrums; ++d)
    {
        status.pattern[(size_t) d].store (xpad.overdubPattern (d));
        if (xpad.muted (d)) mm |= 1 << d;
    }
    status.muteMask.store (mm);
    status.releaseEngaged.store (release.engaged());
    status.releaseCount.store (release.releaseCount());
}
} // namespace ss
