// Small DSP building blocks for Scene Station. Plain C++17, scalar, no JUCE.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ss
{
constexpr double kPi = 3.14159265358979323846;

inline double clamp01 (double x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline double dbToGain (double db) { return db <= -99.0 ? 0.0 : std::pow (10.0, db / 20.0); }
inline double gainToDb (double g) { return g <= 1e-6 ? -120.0 : 20.0 * std::log10 (g); }
// Exponential map 0..1 -> lo..hi (for frequencies and times).
inline double expMap (double x, double lo, double hi) { return lo * std::pow (hi / lo, clamp01 (x)); }
inline double softClip (double x) { return std::tanh (x); }

// One-pole smoother for control values (time constant in ms).
struct Smoother
{
    double y = 0, a = 0;
    void prepare (double fs, double ms) { a = std::exp (-1.0 / (fs * ms * 0.001)); }
    void reset (double v) { y = v; }
    inline double next (double target) { y = target + a * (y - target); return y; }
};

// Topology-preserving state-variable filter (Zavalishin). One instance = one channel.
struct Svf
{
    double ic1 = 0, ic2 = 0, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    double lp = 0, bp = 0, hp = 0;
    void set (double fs, double hz, double q)
    {
        hz = std::min (std::max (hz, 10.0), fs * 0.49);
        g = std::tan (kPi * hz / fs);
        k = 1.0 / std::max (0.05, q);
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    inline void tick (double v0)
    {
        const double v3 = v0 - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1;
        ic2 = 2 * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
};

// Linkwitz-Riley 4th-order crossover (two cascaded Butterworth SVFs per side). Low + high sums flat
// in magnitude; we use two of these for a 3-band split.
struct LR4
{
    Svf l1, l2, h1, h2;
    void set (double fs, double hz)
    {
        const double q = 0.7071067811865476;
        l1.set (fs, hz, q); l2.set (fs, hz, q); h1.set (fs, hz, q); h2.set (fs, hz, q);
    }
    void reset() { l1.reset(); l2.reset(); h1.reset(); h2.reset(); }
    inline void split (double x, double& lo, double& hi)
    {
        l1.tick (x); l2.tick (l1.lp); lo = l2.lp;
        h1.tick (x); h2.tick (h1.hp); hi = h2.hp;
    }
};

// Mono delay line with fractional (cubic) read. Size is a power of two.
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push (double x) { buf[(size_t) w] = (float) x; w = (w + 1) & mask; }
    // d = delay in samples (>= 1) measured from the most recently pushed sample.
    inline double read (double d) const
    {
        d = std::min (std::max (d, 1.0), (double) (mask - 3));
        const double pos = (double) w - d;
        const int i = (int) std::floor (pos);
        const double f = pos - i;
        const double y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    int size() const { return mask + 1; }

private:
    inline double at (int i) const { return buf[(size_t) (i & mask)]; }
    std::vector<float> buf;
    int mask = 0, w = 0;
};

// Delay-line pitch shifter: two crossfaded read taps sweeping through a short window.
// ratio > 1 shifts up, < 1 down.
class PitchShifter
{
public:
    void prepare (double fs) { line.prepare ((int) (fs * 0.2)); window = fs * 0.06; phase = 0; }
    void reset() { line.reset(); phase = 0; }
    inline double process (double x, double ratio)
    {
        line.push (x);
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
        const double p2 = phase + 0.5 - std::floor (phase + 0.5);
        const double a = 1.0 + phase * window, b = 1.0 + p2 * window;
        const double wa = std::sin (kPi * phase), wb = std::sin (kPi * p2);
        return line.read (a) * wa * wa + line.read (b) * wb * wb;
    }

private:
    DelayLine line;
    double window = 2880, phase = 0;
};

// Compact stereo reverb (Freeverb-style: 8 combs + 4 allpasses per channel).
class Reverb
{
public:
    void prepare (double fs)
    {
        static const int combT[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        static const int apT[4] = { 556, 441, 341, 225 };
        const double s = fs / 44100.0;
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 8; ++i) combs[c][i].init ((int) ((combT[i] + c * 23) * s));
            for (int i = 0; i < 4; ++i) aps[c][i].init ((int) ((apT[i] + c * 23) * s));
        }
    }
    void reset()
    {
        for (auto& ch : combs) for (auto& cb : ch) cb.clear();
        for (auto& ch : aps) for (auto& a : ch) a.clear();
    }
    // size 0..1 (decay), damp 0..1
    void set (double size, double damp) { fb = 0.7 + 0.28 * clamp01 (size); dmp = 0.05 + 0.6 * clamp01 (damp); }
    inline void process (double inL, double inR, double& outL, double& outR)
    {
        const double in = (inL + inR) * 0.5 * 0.03;
        double o[2] = { 0, 0 };
        for (int c = 0; c < 2; ++c)
        {
            for (auto& cb : combs[c]) o[c] += cb.tick (in, fb, dmp);
            for (auto& a : aps[c]) o[c] = a.tick (o[c]);
        }
        outL = o[0]; outR = o[1];
    }

private:
    struct Comb
    {
        std::vector<float> b; int i = 0; double st = 0;
        void init (int n) { b.assign ((size_t) std::max (n, 1), 0.0f); i = 0; st = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); st = 0; }
        inline double tick (double x, double fb, double damp)
        {
            const double y = b[(size_t) i];
            st = y * (1 - damp) + st * damp;
            b[(size_t) i] = (float) (x + st * fb);
            if (++i >= (int) b.size()) i = 0;
            return y;
        }
    };
    struct Allpass
    {
        std::vector<float> b; int i = 0;
        void init (int n) { b.assign ((size_t) std::max (n, 1), 0.0f); i = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); }
        inline double tick (double x)
        {
            const double bo = b[(size_t) i];
            b[(size_t) i] = (float) (x + bo * 0.5);
            if (++i >= (int) b.size()) i = 0;
            return bo - x;
        }
    };
    Comb combs[2][8];
    Allpass aps[2][4];
    double fb = 0.84, dmp = 0.2;
};

// Fast deterministic white noise in [-1, 1].
struct Noise
{
    uint32_t s = 0x12345678u;
    inline double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) (int32_t) s / 2147483648.0; }
};

// Envelope follower (attack/release in ms).
struct Follower
{
    double env = 0, a = 0, r = 0;
    void prepare (double fs, double atkMs, double relMs)
    {
        a = std::exp (-1.0 / (fs * atkMs * 0.001));
        r = std::exp (-1.0 / (fs * relMs * 0.001));
    }
    void reset() { env = 0; }
    inline double tick (double x)
    {
        const double v = std::abs (x);
        env = v > env ? v + a * (env - v) : v + r * (env - v);
        return env;
    }
};
} // namespace ss
