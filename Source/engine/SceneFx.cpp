#include "SceneFx.h"

namespace ss
{
const char* sceneName (SceneType t)
{
    switch (t)
    {
        case SceneType::Off:        return "OFF";
        case SceneType::BpfEcho:    return "BPF ECHO";
        case SceneType::Echo:       return "ECHO";
        case SceneType::Noise:      return "NOISE";
        case SceneType::SpiralUp:   return "SPIRAL UP";
        case SceneType::ReverbUp:   return "REVERB UP";
        case SceneType::HpfEcho:    return "HPF ECHO";
        case SceneType::LpfEcho:    return "LPF ECHO";
        case SceneType::CrushEcho:  return "CRUSH ECHO";
        case SceneType::SpiralDown: return "SPIRAL DOWN";
        case SceneType::ReverbDown: return "REVERB DOWN";
    }
    return "";
}

SceneControlNames sceneControlNames (SceneType t)
{
    switch (t)
    {
        case SceneType::BpfEcho:    return { "BPF CUTOFF", "ECHO TIME", "MODULATION" };
        case SceneType::Echo:       return { "WET / DRY", "ECHO TIME", "ECHO FILTER" };
        case SceneType::Noise:      return { "NOISE CUTOFF", "NOISE LEVEL", "MODULATION" };
        case SceneType::SpiralUp:   return { "SPIRAL", "ECHO TIME", "PITCH UP" };
        case SceneType::SpiralDown: return { "SPIRAL", "ECHO TIME", "PITCH DOWN" };
        case SceneType::ReverbUp:
        case SceneType::ReverbDown: return { "REVERB DEPTH", "REVERB SIZE", "REVERB LPF" };
        case SceneType::HpfEcho:    return { "HPF CUTOFF", "ECHO TIME", "MODULATION" };
        case SceneType::LpfEcho:    return { "LPF CUTOFF", "ECHO TIME", "MODULATION" };
        case SceneType::CrushEcho:  return { "CRUSH", "ECHO TIME", "MODULATION" };
        case SceneType::Off:        break;
    }
    return { "SCENE FX", "SUB PARAMETER 1", "SUB PARAMETER 2" };
}

void SceneFx::prepare (double sampleRate)
{
    fs = sampleRate;
    const int maxDelay = (int) (fs * 4.0);   // 2 beats at 30 BPM
    echoL.prepare (maxDelay);
    echoR.prepare (maxDelay);
    psL.prepare (fs);
    psR.prepare (fs);
    reverb.prepare (fs);
    amt.prepare (fs, 15);
    time.prepare (fs, 120);   // echo time changes glide like a tape-speed change
    mix.prepare (fs, 6);
    reset();
}

void SceneFx::reset()
{
    echoL.reset(); echoR.reset(); psL.reset(); psR.reset(); reverb.reset();
    for (auto* f : { &preL, &preR, &echoFiltL, &echoFiltR, &noiseFilt, &noiseFilt2, &revLp[0], &revLp[1], &revHp[0], &revHp[1], &darkL, &darkR })
        f->reset();
    amt.reset (0);
    time.reset (beatSamples * 0.5);
    mix.reset (0);
    crushHoldL = crushHoldR = crushCount = 0;
    fbL = fbR = 0;
}

void SceneFx::set (SceneType t, double amount, double s1, double s2, double bs)
{
    pending = t;
    target = clamp01 (amount);
    sub1 = clamp01 (s1);
    sub2 = clamp01 (s2);
    beatSamples = std::max (bs, 100.0);
}

void SceneFx::process (double& l, double& r, double beat)
{
    // switch effects through a short fade so changing buttons never clicks
    const double fadeTarget = (pending == type && type != SceneType::Off) ? 1.0 : 0.0;
    const double g = mix.next (fadeTarget);
    if (pending != type && g < 1e-3) { type = pending; }

    const double a = amt.next (target);
    const double echoBeats = kEchoBeats[(size_t) echoTimeIndex (sub1)];
    const double lfo = std::sin (2.0 * kPi * beat / 4.0);   // one-bar modulation LFO
    const double modOct = (sub2 - 0.0) * 2.0 * lfo;          // up to +-2 octaves of cutoff movement

    const double xl = l, xr = r;
    double yl = xl, yr = xr;
    double sendL = 0, sendR = 0;   // into the echo
    double fb = 0;                 // echo feedback
    double echoGain = 0;
    bool spiral = false;
    double spiralRatio = 1;
    double delay = time.next (beatSamples * echoBeats);
    double revSend = 0, revGain = 0;

    switch (type)
    {
        case SceneType::BpfEcho:
        {
            const double f = expMap (a, 150, 7000) * std::pow (2.0, modOct * 0.6);
            const double q = 0.9 + 4.0 * a;
            preL.set (fs, f, q); preR.set (fs, f, q);
            preL.tick (xl); preR.tick (xr);
            const double w = std::min (1.0, a * 5.0);
            yl = xl * (1 - w) + preL.bp * w * 1.6;
            yr = xr * (1 - w) + preR.bp * w * 1.6;
            sendL = preL.bp * a; sendR = preR.bp * a;
            fb = 0.3 + 0.45 * a; echoGain = 1.0;
            break;
        }
        case SceneType::HpfEcho:
        {
            const double f = expMap (a, 20, 9000) * std::pow (2.0, modOct * 0.6);
            preL.set (fs, f, 1.3); preR.set (fs, f, 1.3);
            preL.tick (xl); preR.tick (xr);
            yl = preL.hp; yr = preR.hp;
            sendL = yl * a; sendR = yr * a;
            fb = 0.3 + 0.45 * a; echoGain = 1.0;
            break;
        }
        case SceneType::LpfEcho:
        {
            const double f = expMap (1.0 - a, 120, 20000) * std::pow (2.0, modOct * 0.6);
            preL.set (fs, f, 1.3); preR.set (fs, f, 1.3);
            preL.tick (xl); preR.tick (xr);
            yl = preL.lp; yr = preR.lp;
            sendL = yl * a; sendR = yr * a;
            fb = 0.3 + 0.45 * a; echoGain = 1.0;
            break;
        }
        case SceneType::CrushEcho:
        {
            const double bits = 16.0 - 13.0 * a;
            const double steps = std::pow (2.0, bits - 1);
            double hold = 1.0 + a * a * 30.0 * (1.0 + 0.6 * sub2 * lfo);
            hold = std::max (1.0, hold);
            if ((crushCount += 1.0) >= hold)
            {
                crushCount -= hold;
                crushHoldL = std::round (xl * steps) / steps;
                crushHoldR = std::round (xr * steps) / steps;
            }
            const double w = std::min (1.0, a * 6.0);
            yl = xl * (1 - w) + crushHoldL * w;
            yr = xr * (1 - w) + crushHoldR * w;
            sendL = crushHoldL * a; sendR = crushHoldR * a;
            fb = 0.3 + 0.45 * a; echoGain = 1.0;
            break;
        }
        case SceneType::Echo:
        {
            // the knob is a wet/dry balance: the dry dips a little as the echo comes up
            sendL = xl * a; sendR = xr * a;
            fb = 0.25 + 0.55 * a;
            echoGain = std::min (1.0, a * 1.4);
            yl = xl * (1.0 - 0.35 * a); yr = xr * (1.0 - 0.35 * a);
            break;
        }
        case SceneType::Noise:
        {
            double f = expMap (a + 0.25 * sub2 * lfo, 80, 12000);
            noiseFilt.set (fs, f, 0.9);
            noiseFilt2.set (fs, std::min (f * 5.0, fs * 0.45), 0.7);
            noiseFilt.tick (noise.next());
            noiseFilt2.tick (noiseFilt.hp);
            const double level = sub1 * std::pow (a, 0.7) * 0.4;
            yl = xl + noiseFilt2.lp * level;
            yr = xr + noiseFilt2.lp * level;
            break;
        }
        case SceneType::SpiralUp:
        case SceneType::SpiralDown:
        {
            const bool up = type == SceneType::SpiralUp;
            spiral = true;
            spiralRatio = std::pow (2.0, (up ? 1.0 : -1.0) * (0.5 + sub2 * 6.5) / 12.0);
            delay *= 1.0 - 0.7 * a;   // the knob winds the spiral tighter
            sendL = xl * std::min (1.0, a * 3.0); sendR = xr * std::min (1.0, a * 3.0);
            fb = 0.5 + 0.38 * a;
            echoGain = 0.7 * std::min (1.0, a * 3.0);
            if (! up) { yl *= 1.0 - 0.6 * a; yr *= 1.0 - 0.6 * a; }
            break;
        }
        case SceneType::ReverbUp:
        {
            const double hpf = expMap (a, 20, 1800);   // the wash thins out as it builds
            revHp[0].set (fs, hpf, 0.7); revHp[1].set (fs, hpf, 0.7);
            revHp[0].tick (xl); revHp[1].tick (xr);
            sendL = 0; sendR = 0;
            revSend = a;
            revGain = 1.6 * a;
            yl = xl * (1.0 - 0.3 * a * a); yr = xr * (1.0 - 0.3 * a * a);
            break;
        }
        case SceneType::ReverbDown:
        {
            const double f = expMap (1.0 - a, 180, 20000);
            darkL.set (fs, f, 0.8); darkR.set (fs, f, 0.8);
            darkL.tick (xl); darkR.tick (xr);
            yl = darkL.lp * (1.0 - 0.85 * a);
            yr = darkR.lp * (1.0 - 0.85 * a);
            revSend = 0.3 + 0.7 * a;
            revGain = 1.3 * std::min (1.0, a * 2.0);
            break;
        }
        case SceneType::Off: break;
    }

    // ---- echo (shared by the echo-type effects; tails keep ringing after a switch)
    const double el = echoL.read (delay), er = echoR.read (delay);
    double fl = el, fr = er;
    if (type == SceneType::Echo)
    {
        if (sub2 < 0.48)      { const double f = expMap (sub2 / 0.48, 300, 20000); echoFiltL.set (fs, f, 0.7); echoFiltR.set (fs, f, 0.7); echoFiltL.tick (el); echoFiltR.tick (er); fl = echoFiltL.lp; fr = echoFiltR.lp; }
        else if (sub2 > 0.52) { const double f = expMap ((sub2 - 0.52) / 0.48, 20, 4000); echoFiltL.set (fs, f, 0.7); echoFiltR.set (fs, f, 0.7); echoFiltL.tick (el); echoFiltR.tick (er); fl = echoFiltL.hp; fr = echoFiltR.hp; }
    }
    if (spiral) { fl = psL.process (fl, spiralRatio); fr = psR.process (fr, spiralRatio); }
    else { psL.process (0, 1); psR.process (0, 1); }
    const double tailFb = std::max (fb, 0.0);
    // when the effect is off its echo still rings out, decaying
    const double keep = g * tailFb + (1.0 - g) * 0.35;
    echoL.push (softClip ((sendL * g + fl * keep) * 0.9) / 0.9);
    echoR.push (softClip ((sendR * g + fr * keep) * 0.9) / 0.9);
    const double echoOutGain = g * echoGain + (1.0 - g) * 0.6;

    // ---- reverb
    const double revSize = (type == SceneType::ReverbUp || type == SceneType::ReverbDown) ? 0.35 + 0.65 * sub1 : 0.6;
    reverb.set (revSize, 0.3);
    const double rinL = (type == SceneType::ReverbUp ? revHp[0].hp : xl) * revSend * g;
    const double rinR = (type == SceneType::ReverbUp ? revHp[1].hp : xr) * revSend * g;
    double rl, rr;
    reverb.process (rinL, rinR, rl, rr);
    const double lpf = expMap (sub2, 700, 20000);
    revLp[0].set (fs, lpf, 0.7); revLp[1].set (fs, lpf, 0.7);
    revLp[0].tick (rl); revLp[1].tick (rr);
    const double revOut = g * revGain + (1.0 - g) * 0.8;

    // fade between the dry input and this effect
    l = xl + g * (yl - xl) + el * echoOutGain + revLp[0].lp * revOut;
    r = xr + g * (yr - xr) + er * echoOutGain + revLp[1].lp * revOut;
}
} // namespace ss

namespace ss
{
const char* echoTimeName (int i)
{
    static const char* n[kNumEchoTimes] = { "1/16", "1/8", "1/4", "1/3", "3/8", "1/2", "3/4", "1/1", "2/1" };
    return n[std::min (std::max (i, 0), kNumEchoTimes - 1)];
}
} // namespace ss
