#include "XPad.h"

namespace ss
{
const char* xsoundName (XSound s)
{
    switch (s)
    {
        case XSound::Kick:  return "KICK";
        case XSound::Snare: return "SNARE";
        case XSound::Clap:  return "CLAP";
        case XSound::HiHat: return "HI HAT";
        case XSound::Roll:  return "ROLL";
    }
    return "";
}

const char* xpadZoneName (int z)
{
    static const char* n[kNumXPadZones] = { "1/8", "1/4", "1/2", "1/1", "2/1" };
    return n[std::min (std::max (z, 0), kNumXPadZones - 1)];
}

void XPad::prepare (double sampleRate)
{
    fs = sampleRate;
    for (auto& c : rollCap) c.assign ((size_t) (fs * 8.0), 0.0f);
    rollMix.prepare (fs, 3);
    reset();
}

void XPad::reset()
{
    for (auto& v : voices) v.drum = -1;
    effectOn = latched = rolling = overdub = false;
    rollN = 0;
    rollMix.reset (0);
    pattern.fill (0);
    mutes.fill (false);
    odStep = skipStep = -1;
}

void XPad::set (const Params& np) { p = np; }

void XPad::trigger (int drum, double gain)
{
    auto& v = voices[(size_t) nextVoice];
    nextVoice = (nextVoice + 1) % kMaxVoices;
    v = Voice();
    v.drum = drum;
    v.gain = gain;
    v.ratio = std::pow (2.0, p.pitch);   // PITCH: +-1 octave
    v.n.s = 0x9e3779b9u * (uint32_t) (nextVoice + 1);
    switch (drum)
    {
        case 1: v.f1.set (fs, 3200 * v.ratio, 0.8); break;              // snare noise
        case 2: v.f1.set (fs, 1150 * v.ratio, 1.6); break;              // clap
        case 3: v.f1.set (fs, std::min (7500 * v.ratio, fs * 0.45), 0.7); v.f2.set (fs, std::min (11000 * v.ratio, fs * 0.45), 1.2); break;
        default: break;
    }
}

double XPad::renderVoice (Voice& v, double& right)
{
    if (const auto& s = samples[(size_t) v.drum])
    {
        const int i = (int) v.pos;
        if (i + 1 >= (int) s->l.size()) { v.drum = -1; right = 0; return 0; }
        const double f = v.pos - i;
        const double l = s->l[(size_t) i] + f * (s->l[(size_t) i + 1] - s->l[(size_t) i]);
        const auto& rr = s->r.empty() ? s->l : s->r;
        right = (rr[(size_t) i] + f * (rr[(size_t) i + 1] - rr[(size_t) i])) * v.gain;
        v.pos += s->rate / fs * v.ratio;
        return l * v.gain;
    }

    const double t = v.t;
    double y = 0, end = 1.0;
    switch (v.drum)
    {
        case 0:   // KICK: pitch-swept sine with a click
        {
            const double f = (46.0 + 120.0 * std::exp (-t / 0.032)) * v.ratio;
            v.ph += f / fs;
            y = std::sin (2 * kPi * v.ph) * std::exp (-t / 0.30) + v.n.next() * std::exp (-t / 0.002) * 0.25;
            y = std::tanh (y * 1.6) * 0.9;
            end = 1.2;
            break;
        }
        case 1:   // SNARE: body tone + band-passed noise
        {
            v.ph += 185.0 * v.ratio / fs;
            v.ph2 += 330.0 * v.ratio / fs;
            v.f1.tick (v.n.next());
            y = (0.5 * std::sin (2 * kPi * v.ph) + 0.25 * std::sin (2 * kPi * v.ph2)) * std::exp (-t / 0.055)
              + v.f1.bp * 1.3 * std::exp (-t / 0.15);
            end = 0.7;
            break;
        }
        case 2:   // CLAP: three quick bursts and a tail
        {
            v.f1.tick (v.n.next());
            double env = 0;
            for (double t0 : { 0.0, 0.010, 0.021 }) if (t >= t0) env += std::exp (-(t - t0) / 0.0055);
            if (t >= 0.03) env += 0.8 * std::exp (-(t - 0.03) / 0.13);
            y = v.f1.bp * env * 1.7;
            end = 0.7;
            break;
        }
        case 3:   // HI HAT: metallic square cluster + noise, high-passed
        {
            static const double fr[6] = { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };
            double m = 0;
            for (int k = 0; k < 6; ++k) m += std::sin (2 * kPi * fr[k] * 4.0 * v.ratio * t) > 0 ? 1.0 : -1.0;
            v.f1.tick (m * 0.15 + v.n.next() * 0.6);
            v.f2.tick (v.f1.hp);
            y = (v.f1.hp * 0.7 + v.f2.bp * 0.6) * std::exp (-t / 0.045);
            end = 0.35;
            break;
        }
        default: break;
    }
    v.t += v.ratio / fs;   // pitching up also shortens the sound, like a faster sample
    if (v.t > end) v.drum = -1;
    right = y * v.gain;
    return y * v.gain;
}

void XPad::recordHit (int drum, const Tempo& tempo)
{
    if (! overdub) return;
    const double rel = tempo.beat() - odOrigin;
    const int step = ((int) std::floor (rel * 4.0 + 0.5) % kOverdubSteps + kOverdubSteps) % kOverdubSteps;
    pattern[(size_t) drum] |= (uint16_t) (1u << step);
    // the hit already sounded; don't fire it again if it rounded onto the step about to play
    if (step != odStep) skipStep = step;
}

void XPad::hit (int drum, const Tempo& tempo)
{
    if (drum < 0 || drum >= kNumDrums) return;
    if (overdub && p.hold) { mutes[(size_t) drum] = ! mutes[(size_t) drum]; return; }   // HOLD = MUTE in overdub
    trigger (drum);
    recordHit (drum, tempo);
}

void XPad::toggleOverdub (const Tempo& tempo)
{
    if (overdub)
    {
        // pressing OVERDUB again stops playback and erases the loop
        overdub = false;
        pattern.fill (0);
        mutes.fill (false);
        odStep = skipStep = -1;
        return;
    }
    overdub = true;
    odOrigin = p.quantize ? std::floor (tempo.beat()) : tempo.beat();
    odStep = skipStep = -1;
}

void XPad::deleteSound (int drum)
{
    if (drum < 0 || drum >= kNumDrums) return;
    pattern[(size_t) drum] = 0;
    mutes[(size_t) drum] = false;
}

void XPad::process (const Tempo& tempo, double& trackL, double& trackR, double& dl, double& dr)
{
    const double beat = tempo.beat();

    // ---- strip touch + HOLD latch
    if (p.xTouch && p.hold) latched = true;
    if (! p.hold) latched = false;
    const bool on = p.xTouch || latched;
    if (on && ! effectOn)
    {
        gridOrigin = beat;
        lastBeat = beat - 1e-9;
        if (p.xsound != XSound::Roll && ! p.quantize) { trigger ((int) p.xsound); recordHit ((int) p.xsound, tempo); }
        if (p.xsound == XSound::Roll) { rolling = true; rollN = 0; }
    }
    effectOn = on;

    const double div = kXPadBeats[(size_t) xpadZone (p.xPos)];
    if (effectOn && p.xsound != XSound::Roll)
    {
        // repeats: on the tempo grid with QUANTIZE, from the touch point without
        const double ref = p.quantize ? 0.0 : gridOrigin;
        if (std::floor ((beat - ref) / div) != std::floor ((lastBeat - ref) / div))
        {
            trigger ((int) p.xsound, 0.8);
            recordHit ((int) p.xsound, tempo);
        }
    }
    lastBeat = beat;

    // ---- overdub loop playback
    if (overdub)
    {
        const double rel = beat - odOrigin;
        const int step = ((int) std::floor (rel * 4.0) % kOverdubSteps + kOverdubSteps) % kOverdubSteps;
        if (step != odStep)
        {
            odStep = step;
            for (int d = 0; d < kNumDrums; ++d)
                if ((pattern[(size_t) d] >> step) & 1u && ! mutes[(size_t) d] && step != skipStep) trigger (d, 0.95);
            if (step == skipStep) skipStep = -1;
        }
    }

    // ---- ROLL of the incoming track
    const bool wantRoll = effectOn && p.xsound == XSound::Roll;
    if (wantRoll && ! rolling) { rolling = true; rollN = 0; }
    const double rm = rollMix.next (wantRoll ? 1.0 : 0.0);
    if (rolling)
    {
        const long long L = std::max (64LL, (long long) (div * tempo.samplesPerBeat()));
        const long long n = rollN++;
        const double in[2] = { trackL, trackR };
        double loop[2] = { trackL, trackR };
        for (int c = 0; c < 2; ++c)
        {
            auto& cap = rollCap[c];
            if (n < (long long) cap.size()) cap[(size_t) n] = (float) in[c];
            if (n >= L)
            {
                const long long idx = n % L;
                if (idx < (long long) cap.size()) loop[c] = cap[(size_t) idx];
            }
        }
        const double bal = p.xLevel;   // X-PAD LEVEL balances the loop against the track
        trackL = trackL + rm * ((loop[0] * bal + trackL * (1.0 - bal)) - trackL);
        trackR = trackR + rm * ((loop[1] * bal + trackR * (1.0 - bal)) - trackR);
        if (! wantRoll && rm < 1e-3) rolling = false;
    }

    // ---- drum voices
    dl = dr = 0;
    for (auto& v : voices)
        if (v.drum >= 0)
        {
            double r = 0;
            dl += renderVoice (v, r);
            dr += r;
        }
    // pads sit at about -4 dB under a full-scale track at the default level
    dl *= p.xLevel * 0.6;
    dr *= p.xLevel * 0.6;
}
} // namespace ss
