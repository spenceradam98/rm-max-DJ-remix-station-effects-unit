#include "IsolateFx.h"

namespace ss
{
const char* isolateName (IsolateMode m)
{
    switch (m)
    {
        case IsolateMode::Off:       return "OFF";
        case IsolateMode::Isolator:  return "ISOLATOR";
        case IsolateMode::CutAdd:    return "CUT/ADD";
        case IsolateMode::TransRoll: return "TRANS/ROLL";
        case IsolateMode::GateDrive: return "GATE/DRIVE";
    }
    return "";
}

double isolateDivision (double m)
{
    m = std::abs (m);
    if (m <= 0.25) return 1.0;
    if (m <= 0.5) return 0.5;
    if (m <= 0.75) return 0.25;
    return 0.125;
}

namespace { constexpr double kDead = 0.03; }   // knob dead zone around centre

void IsolateFx::prepare (double sampleRate)
{
    fs = sampleRate;
    for (int c = 0; c < 2; ++c)
    {
        x1[c].set (fs, kIsoLowHz);
        x2[c].set (fs, kIsoHighHz);
        comp[c].set (fs, kIsoHighHz);
    }
    for (auto& b : bands)
    {
        b.knob.prepare (fs, 12);
        b.gate.prepare (fs, 2);
        b.rollMix.prepare (fs, 3);
        b.chop.prepare (fs, 1.5);
        for (auto& e : b.echo) e.prepare ((int) (fs * 4.0));
        for (auto& c : b.cap) c.assign ((size_t) (fs * 4.0), 0.0f);
        b.fast.prepare (fs, 0.5, 25);
        b.slow.prepare (fs, 15, 250);
        b.env.prepare (fs, 0.3, 40);
    }
    fade.prepare (fs, 6);
    reset();
}

void IsolateFx::reset()
{
    for (int c = 0; c < 2; ++c) { x1[c].reset(); x2[c].reset(); comp[c].reset(); }
    for (auto& b : bands)
    {
        b.knob.reset (0); b.gate.reset (1); b.rollMix.reset (0); b.chop.reset (1);
        for (auto& e : b.echo) e.reset();
        for (auto& f : b.filt) f.reset();
        b.fast.reset(); b.slow.reset(); b.env.reset();
        b.rolling = false; b.rollN = 0; b.gateGain = 1;
    }
    fade.reset (0);
    mode = pending = IsolateMode::Off;
}

void IsolateFx::set (IsolateMode m, const std::array<double, 3>& k, double bs)
{
    pending = m;
    for (int i = 0; i < 3; ++i) target[(size_t) i] = std::min (1.0, std::max (-1.0, k[(size_t) i]));
    beatSamples = std::max (bs, 100.0);
}

void IsolateFx::tickBandControl (Band& b, int bi, double k, double mono)
{
    const double m = std::abs (k);

    // CUT on the LOW band keeps transients (the kick) and removes the sustained bass
    const double f = b.fast.tick (mono), s = b.slow.tick (mono);
    kickKeep[(size_t) bi] = clamp01 ((f / (s + 1e-6) - 1.1) * 1.5);

    // GATE: threshold rises as the knob turns left
    const double e = b.env.tick (mono);
    if (mode == IsolateMode::GateDrive && k < -kDead)
    {
        const double thr = dbToGain (-60.0 + 54.0 * m);
        b.gateGain = b.gate.next (e > thr ? 1.0 : 0.0);
    }
    else b.gateGain = b.gate.next (1.0);

    // ROLL engage / release
    const bool wantRoll = mode == IsolateMode::TransRoll && k > kDead;
    if (wantRoll && ! b.rolling) { b.rolling = true; b.rollN = 0; }
    if (! wantRoll && b.rolling && b.rollMix.y < 1e-3) b.rolling = false;
}

double IsolateFx::processBand (Band& b, int bi, int ch, double x, double k)
{
    const double m = std::abs (k);
    if (m <= kDead && ! b.rolling) return x;
    switch (mode)
    {
        case IsolateMode::Isolator:
            return k < 0 ? x * (1.0 + k) * (1.0 + k) : x * (1.0 + k);

        case IsolateMode::CutAdd:
        {
            if (k < 0)
            {
                if (bi == 0) return x * (1.0 - m * (1.0 - kickKeep[0]));
                auto& f = b.filt[ch];
                if (bi == 1) { f.set (fs, expMap (m, kIsoLowHz, kIsoHighHz), 0.9); f.tick (x); return f.hp * (1.0 - 0.3 * m); }
                f.set (fs, expMap (1.0 - m, kIsoHighHz, 20000), 0.9); f.tick (x); return f.lp;
            }
            const double d = isolateDivision (m) * beatSamples;
            auto& line = b.echo[ch];
            const double e = line.read (d);
            line.push (softClip (x + e * 0.45));
            return x + e * std::min (1.0, (m - kDead) * 10.0) * 0.75;
        }

        case IsolateMode::TransRoll:
        {
            if (k < 0)
            {
                return x;   // TRANS is applied in process() with a shared, smoothed chop
            }
            // ROLL: capture from the moment the knob left centre and loop the first `div` beats
            auto& cap = b.cap[ch];
            const long long L = std::max (64LL, (long long) (isolateDivision (m) * beatSamples));
            const long long n = b.rollN;
            if (n < (long long) cap.size()) cap[(size_t) n] = (float) x;
            if (n < L) return x;
            const long long idx = n % L;
            return idx < (long long) cap.size() ? (double) cap[(size_t) idx] : x;
        }

        case IsolateMode::GateDrive:
        {
            if (k < 0) return x * b.gateGain;
            const double drive = 1.0 + m * 14.0;
            return std::tanh (x * drive) / std::sqrt (drive);
        }

        case IsolateMode::Off: break;
    }
    return x;
}

void IsolateFx::process (double& l, double& r, double beat)
{
    const double g = fade.next ((pending == mode && mode != IsolateMode::Off) ? 1.0 : 0.0);
    if (pending != mode && g < 1e-3)
    {
        mode = pending;
        for (auto& b : bands) { b.rolling = false; b.rollMix.reset (0); }
    }

    double band[2][3];
    const double in[2] = { l, r };
    for (int c = 0; c < 2; ++c)
    {
        double lo, rest, mid, hi, a, bb;
        x1[c].split (in[c], lo, rest);
        x2[c].split (rest, mid, hi);
        comp[c].split (lo, a, bb);   // all-pass the low band so the three bands sum flat
        band[c][0] = a + bb;
        band[c][1] = mid;
        band[c][2] = hi;
    }

    double outL = 0, outR = 0;
    for (int i = 0; i < 3; ++i)
    {
        auto& b = bands[(size_t) i];
        const double k = b.knob.next (target[(size_t) i]);
        if (! (mode == IsolateMode::TransRoll && k < -kDead)) b.chop.next (1.0);
        tickBandControl (b, i, k, 0.5 * (band[0][i] + band[1][i]));
        const double rm = b.rollMix.next (b.rolling && mode == IsolateMode::TransRoll && k > kDead ? 1.0 : 0.0);
        double yl, yr;
        if (mode == IsolateMode::TransRoll && (b.rolling || rm > 0))
        {
            const double kk = std::max (k, kDead + 1e-3);
            const double pl = processBand (b, i, 0, band[0][i], kk);
            // each channel has its own capture buffer; both use the same sample index
            const double pr = processBand (b, i, 1, band[1][i], kk);
            ++b.rollN;
            yl = band[0][i] + rm * (pl - band[0][i]);
            yr = band[1][i] + rm * (pr - band[1][i]);
        }
        else
        {
            yl = processBand (b, i, 0, band[0][i], k);
            yr = processBand (b, i, 1, band[1][i], k);
            if (mode == IsolateMode::TransRoll && k < -kDead)
            {
                // smooth the transformer chops (2 ms) so they don't click
                const double div = isolateDivision (k);
                const double ph = beat / div - std::floor (beat / div);
                const double sm = b.chop.next (ph < 0.5 ? 1.0 : 0.0);
                yl = band[0][i] * sm;
                yr = band[1][i] * sm;
            }
        }
        outL += band[0][i] + g * (yl - band[0][i]);
        outR += band[1][i] + g * (yr - band[1][i]);
    }
    l = outL;
    r = outR;
}
} // namespace ss
