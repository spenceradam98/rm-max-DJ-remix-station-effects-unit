#include "Tempo.h"
#include "Dsp.h"

namespace ss
{
// ------------------------------------------------------------------ BpmDetector
void BpmDetector::prepare (double sampleRate)
{
    fs = sampleRate;
    hop = (int) std::max (64.0, std::round (fs / 375.0));
    frameRate = fs / hop;
    lpA = std::exp (-2.0 * kPi * 180.0 / fs);
    envA = std::exp (-1.0 / (fs * 0.008));   // emphasise kick and bass for onset energy
    onset.assign ((size_t) (frameRate * 6.0), 0.0f);
    reset();
}

void BpmDetector::reset()
{
    std::fill (onset.begin(), onset.end(), 0.0f);
    onsetPos = filled = hopCount = sinceAnalysis = 0;
    energy = lastLog = lp1 = lp2 = 0;
    isLocked = hasFailed = false;
}

void BpmDetector::push (double x)
{
    lp1 = x + lpA * (lp1 - x);
    lp2 = lp1 + lpA * (lp2 - lp1);
    // full band and low band both count, low band weighted
    // smoothed power (8 ms) so steady low tones don't flicker between onset frames
    const double pw = x * x * 0.3 + lp2 * lp2;
    energy = pw + envA * (energy - pw);
    if (++hopCount < hop) return;
    hopCount = 0;
    const double lg = std::log (1e-9 + energy);
    const double flux = std::max (0.0, lg - lastLog);
    lastLog = lg;
    onset[(size_t) onsetPos] = (float) flux;
    onsetPos = (onsetPos + 1) % (int) onset.size();
    filled = std::min (filled + 1, (int) onset.size());
    if (++sinceAnalysis >= (int) (frameRate * 0.5)) { sinceAnalysis = 0; analyse(); }
}

void BpmDetector::analyse()
{
    const int n = (int) onset.size();
    if (filled < (int) (frameRate * 3.0)) return;
    // linearise the ring, remove the mean
    std::vector<double> o ((size_t) filled);
    double mean = 0;
    for (int i = 0; i < filled; ++i)
    {
        o[(size_t) i] = onset[(size_t) ((onsetPos - filled + i + n) % n)];
        mean += o[(size_t) i];
    }
    mean /= filled;
    double var = 0;
    for (auto& v : o) v -= mean;
    {
        // smooth the onset curve (5-tap triangle) so fractional lags can be interpolated
        std::vector<double> sm (o.size(), 0.0);
        for (int i = 0; i < filled; ++i)
        {
            double acc = 0, w = 0;
            for (int k = -2; k <= 2; ++k)
                if (i + k >= 0 && i + k < filled) { const double wk = 3 - std::abs (k); acc += wk * o[(size_t) (i + k)]; w += wk; }
            sm[(size_t) i] = acc / w;
        }
        o.swap (sm);
    }
    for (auto& v : o) var += v * v;
    if (var < 1e-6) { hasFailed = true; return; }

    const int minLag = (int) std::floor (frameRate * 60.0 / 180.0);
    const int maxLag = (int) std::ceil (frameRate * 60.0 / 70.0);
    std::vector<double> ac ((size_t) (maxLag * 4 + 8), 0.0);
    for (int lag = minLag / 2; lag <= std::min (maxLag * 4 + 6, filled - 1); ++lag)
    {
        double s = 0;
        for (int i = lag; i < filled; ++i) s += o[(size_t) i] * o[(size_t) (i - lag)];
        ac[(size_t) lag] = s / (filled - lag);
    }
    auto acAt = [&] (double lg)
    {
        const int i = (int) std::floor (lg);
        if (i < 0 || i + 1 >= (int) ac.size()) return 0.0;
        const double f = lg - i;
        return ac[(size_t) i] * (1 - f) + ac[(size_t) (i + 1)] * f;
    };
    // score each candidate beat period by the periodicity at 1, 2, 3 and 4 times it (beats and bar)
    // plus a little of the half period (off-beats)
    double best = -1, bestScore = 0, sum = 0;
    int count = 0;
    auto scoreAt = [&] (double lg)
    {
        double score = acAt (lg) + 0.8 * acAt (2 * lg) + 0.6 * acAt (3 * lg) + 0.6 * acAt (4 * lg) + 0.2 * acAt (lg * 0.5);
        // gentle preference for the middle of the range, where most dance tempos sit
        const double bpmHere = 60.0 * frameRate / lg;
        return score * (1.0 + 0.1 * std::exp (-std::pow ((bpmHere - 124.0) / 30.0, 2.0)));
    };
    for (double lg = minLag; lg <= maxLag; lg += 0.25)
    {
        const double score = scoreAt (lg);
        sum += std::max (0.0, score);
        ++count;
        if (score > bestScore) { bestScore = score; best = lg; }
    }
    const double avg = sum / std::max (1, count);
    if (best < 0 || bestScore < avg * 1.6 || bestScore < var / filled * 0.05) { hasFailed = true; return; }
    // double-time check: if every beat is as strong as the bar pulse at half the period (drum & bass,
    // fast techno), report the faster tempo, as long as it stays in range
    if (best * 0.5 >= minLag)
    {
        double hb = best * 0.5, hs = -1e30;
        for (double lg = best * 0.5 - 0.5; lg <= best * 0.5 + 0.5; lg += 0.25)
            if (scoreAt (lg) > hs) { hs = scoreAt (lg); hb = lg; }
        if (acAt (hb) > 0.8 * acAt (best)) best = hb;
    }
    auto oAt = [&] (double t)
    {
        const int i = (int) std::floor (t);
        const double f = t - i;
        return o[(size_t) i] * (1 - f) + o[(size_t) (i + 1)] * f;
    };
    auto corr = [&] (double lg)
    {
        double sc = 0;
        int used = 0;
        for (int k = 1; k <= 4; ++k)
        {
            const double d = k * lg;
            if (d + 2 >= filled * 0.75) break;
            double s2 = 0;
            const int start = (int) std::ceil (d) + 1;
            for (int i = start; i < filled; ++i) s2 += o[(size_t) i] * oAt (i - d);
            sc += s2 / (filled - start);
            ++used;
        }
        return used > 0 ? sc / used : 0.0;
    };
    double lag = best, bestComb = -1e30;
    for (double lg = best - 0.5; lg <= best + 0.5; lg += 0.02)
    {
        const double sc = corr (lg);
        if (sc > bestComb) { bestComb = sc; lag = lg; }
    }
    double bpmNew = 60.0 * frameRate / lag;
    while (bpmNew < 70) bpmNew *= 2;
    while (bpmNew > 180) bpmNew *= 0.5;
    // the display shows one decimal; smooth small wobble, jump on real changes
    current = (isLocked && std::abs (bpmNew - current) < 1.5) ? current * 0.7 + bpmNew * 0.3 : bpmNew;
    isLocked = true;
    hasFailed = false;
}

// ------------------------------------------------------------------ Tempo
void Tempo::prepare (double sampleRate)
{
    fs = sampleRate;
    detector.prepare (fs);
    reset();
}

void Tempo::reset()
{
    detector.reset();
    beatPos = 0;
    prevBeat = -1e-9;
    taps.clear();
}

void Tempo::beginBlock (const HostInfo& host, int bpmModeTap, double tapBpm, bool followHost)
{
    tapped = tapBpm;
    hostDriven = followHost && host.hasTempo && host.bpm > 1;
    if (hostDriven)
    {
        curBpm = host.bpm;
        src = 2;
        if (host.playing && host.hasPosition)
        {
            // lock the phase to the host; keep our own count between blocks when stopped
            beatPos = host.ppq;
            prevBeat = beatPos - curBpm / (60.0 * fs);
        }
    }
    else if (bpmModeTap)
    {
        curBpm = tapped;
        src = 1;
    }
    else
    {
        curBpm = detector.locked() ? detector.bpm() : tapped;
        src = 0;
    }
    curBpm = std::min (std::max (curBpm, 20.0), 400.0);
}

void Tempo::tap (double now)
{
    if (! taps.empty() && (now - taps.back() > 2.0 || now < taps.back())) taps.clear();
    taps.push_back (now);
    if (taps.size() > 8) taps.erase (taps.begin());
    if (taps.size() >= 2)
    {
        const double avg = (taps.back() - taps.front()) / (double) (taps.size() - 1);
        if (avg > 0.05) tapped = std::min (std::max (60.0 / avg, 40.0), 250.0);
    }
}

void Tempo::tick (double mono)
{
    detector.push (mono);
    prevBeat = beatPos;
    // NUDGE: speed the clock up or slow it down by 4 % while held (shifts X-PAD timing)
    beatPos += curBpm / (60.0 * fs) * (1.0 + 0.04 * nudgeDir);
}

bool Tempo::crossed (double division) const
{
    return std::floor (beatPos / division) != std::floor (prevBeat / division);
}
} // namespace ss
