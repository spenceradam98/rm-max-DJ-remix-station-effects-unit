// Engine tests: run with ctest or directly. No framework, exits non-zero on failure.
#include <cmath>
#include <cstdio>
#include <vector>

#include "Engine.h"
#include "Presets.h"

using namespace ss;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000;
constexpr int BLOCK = 256;

struct Rig
{
    Engine e;
    Params p;
    HostInfo host;
    std::vector<float> L, R;
    Rig() { e.prepare (SR, BLOCK); host.hasTempo = true; host.bpm = 120; host.playing = true; host.hasPosition = true; }

    // Runs `seconds` of audio from gen(sampleIndex) and returns the output (mono sum per sample).
    template <typename Gen>
    std::vector<float> run (double seconds, Gen gen, bool advanceHost = true)
    {
        const int total = (int) (seconds * SR);
        std::vector<float> out;
        out.reserve ((size_t) total);
        float bl[BLOCK], br[BLOCK];
        for (int done = 0; done < total; done += BLOCK)
        {
            const int n = std::min (BLOCK, total - done);
            for (int i = 0; i < n; ++i) { const float x = gen (pos + i); bl[i] = x; br[i] = x; }
            float* ptr[2] = { bl, br };
            e.setParams (p);
            e.process (ptr, 2, ptr, 2, n, host);
            if (advanceHost) host.ppq += n * host.bpm / 60.0 / SR;
            for (int i = 0; i < n; ++i) out.push_back (0.5f * (bl[i] + br[i]));
            pos += n;
        }
        return out;
    }
    long long pos = 0;
};

static double rms (const std::vector<float>& x, size_t from = 0, size_t to = 0)
{
    if (to == 0 || to > x.size()) to = x.size();
    double s = 0;
    for (size_t i = from; i < to; ++i) s += (double) x[i] * x[i];
    return to > from ? std::sqrt (s / (double) (to - from)) : 0;
}

static bool finite (const std::vector<float>& x)
{
    for (float v : x) if (! std::isfinite (v) || std::abs (v) > 20.0f) return false;
    return true;
}

static float sine (long long i, double hz = 220, float amp = 0.3f) { return amp * (float) std::sin (2 * kPi * hz * (double) i / SR); }

// A four-on-the-floor test loop: kick-like thumps on every beat at `bpm`, plus a bass tone.
static float loop (long long i, double bpm)
{
    const double spb = SR * 60.0 / bpm;
    const double t = std::fmod ((double) i, spb) / SR;
    const double kick = std::sin (2 * kPi * (50 + 80 * std::exp (-t / 0.03)) * t) * std::exp (-t / 0.12);
    // off-beat hat: a short burst of deterministic noise
    const double th = std::fmod ((double) i + spb * 0.5, spb) / SR;
    const double hat = std::sin ((double) i * 1.7) * std::sin ((double) i * 0.37 + 1.0) * std::exp (-th / 0.02);
    return (float) (0.6 * kick + 0.2 * hat + 0.1 * std::sin (2 * kPi * 110 * (double) i / SR));
}

static void testBypassIsTransparent()
{
    Rig r;
    auto out = r.run (0.5, [] (long long i) { return sine (i); });
    // with every effect off the output equals the input (after the crossover's all-pass phase shift,
    // compare level rather than samples)
    std::vector<float> in;
    for (long long i = 0; i < (long long) out.size(); ++i) in.push_back (sine (i));
    const double a = rms (out, 4800), b = rms (in, 4800);
    CHECK (std::abs (gainToDb (a / b)) < 0.2, "bypass level changed by %.2f dB", gainToDb (a / b));
    CHECK (finite (out), "bypass produced non-finite output");
}

static void testSceneKnobAtZeroIsDry()
{
    for (int s = 1; s <= kNumScenes; ++s)
    {
        Rig r;
        r.p.scene = (SceneType) s;
        r.p.sceneAmount = 0;
        r.p.sub1 = 0.625; r.p.sub2 = (s == (int) SceneType::Noise) ? 1.0 : 0.5;
        auto out = r.run (0.5, [] (long long i) { return sine (i); });
        const double d = gainToDb (rms (out, 9600) / rms (std::vector<float> (out.size(), 0.3f / std::sqrt (2.0f))));
        CHECK (std::abs (d) < 0.5, "%s at knob 0 changed level by %.2f dB", sceneName ((SceneType) s), d);
    }
}

static void testSceneEffectsAreStable()
{
    for (int s = 1; s <= kNumScenes; ++s)
        for (double amt : { 0.3, 0.7, 1.0 })
        {
            Rig r;
            r.p.scene = (SceneType) s;
            r.p.sceneAmount = amt;
            r.p.sub2 = 1.0;
            auto out = r.run (3.0, [] (long long i) { return loop (i, 120); });
            CHECK (finite (out), "%s at %.1f blew up", sceneName ((SceneType) s), amt);
            CHECK (rms (out, 48000) > 0.01, "%s at %.1f went silent", sceneName ((SceneType) s), amt);
        }
}

static void testEchoRepeatsAtTempo()
{
    Rig r;
    r.p.scene = SceneType::Echo;
    r.p.sceneAmount = 0.6;
    r.p.sub1 = 0.625;     // 1/2 beat = 250 ms at 120 BPM
    r.p.sub2 = 0.5;       // flat echo filter
    // let the knob smoother settle on silence, then one click
    r.run (0.3, [] (long long) { return 0.0f; });
    const long long start = r.pos;
    auto out = r.run (1.0, [start] (long long i) { return i - start < 48 ? 0.8f : 0.0f; });
    // find the strongest peak after 50 ms
    size_t best = 2400;
    for (size_t i = 2400; i < out.size(); ++i) if (std::abs (out[i]) > std::abs (out[best])) best = i;
    const double ms = 1000.0 * (double) best / SR;
    CHECK (std::abs (ms - 250.0) < 6.0, "first echo at %.1f ms, expected 250", ms);
}

static void testFilterEchoSweeps()
{
    // LPF ECHO fully up removes a high tone; HPF ECHO fully up removes a low one
    {
        Rig r;
        r.p.scene = SceneType::LpfEcho;
        r.p.sceneAmount = 1.0;
        r.p.sub2 = 0;
        auto out = r.run (1.0, [] (long long i) { return sine (i, 6000); });
        CHECK (rms (out, 24000) < 0.3 / std::sqrt (2.0) * 0.1, "LPF ECHO didn't cut 6 kHz (rms %.4f)", rms (out, 24000));
    }
    {
        Rig r;
        r.p.scene = SceneType::HpfEcho;
        r.p.sceneAmount = 1.0;
        r.p.sub2 = 0;
        auto out = r.run (1.0, [] (long long i) { return sine (i, 80); });
        CHECK (rms (out, 24000) < 0.3 / std::sqrt (2.0) * 0.1, "HPF ECHO didn't cut 80 Hz (rms %.4f)", rms (out, 24000));
    }
}

static void testNoiseIgnoresSource()
{
    Rig r;
    r.p.srcInput = false;
    r.p.srcXPad = false;
    r.p.scene = SceneType::Noise;
    r.p.sceneAmount = 0.8;
    r.p.sub1 = 1.0;
    auto out = r.run (0.5, [] (long long) { return 0.0f; });
    CHECK (rms (out, 12000) > 0.01, "NOISE should sound even with FX SOURCE off (rms %.4f)", rms (out, 12000));
}

static void testSourceOffBypassesEffects()
{
    Rig r;
    r.p.srcInput = false;
    r.p.scene = SceneType::LpfEcho;
    r.p.sceneAmount = 1.0;
    auto out = r.run (0.5, [] (long long i) { return sine (i, 6000); });
    const double d = gainToDb (rms (out, 12000) / (0.3 / std::sqrt (2.0)));
    CHECK (std::abs (d) < 0.5, "INPUT source off should pass the track dry (%.2f dB)", d);
}

static void testIsolatorKillsBands()
{
    struct Case { int band; double hz; };
    for (Case c : { Case { 0, 60 }, Case { 1, 1000 }, Case { 2, 9000 } })
    {
        Rig r;
        r.p.isolate = IsolateMode::Isolator;
        r.p.bands[(size_t) c.band] = -1.0;
        auto out = r.run (0.6, [c] (long long i) { return sine (i, c.hz); });
        const double d = gainToDb (rms (out, 14400) / (0.3 / std::sqrt (2.0)));
        CHECK (d < -20, "ISOLATOR band %d kill only %.1f dB", c.band, d);
        // the other bands still pass
        Rig r2;
        r2.p.isolate = IsolateMode::Isolator;
        r2.p.bands[(size_t) ((c.band + 1) % 3)] = -1.0;
        auto out2 = r2.run (0.6, [c] (long long i) { return sine (i, c.hz); });
        const double d2 = gainToDb (rms (out2, 14400) / (0.3 / std::sqrt (2.0)));
        CHECK (d2 > -4, "killing another band cut band %d by %.1f dB", c.band, d2);
    }
    // boost
    Rig r;
    r.p.isolate = IsolateMode::Isolator;
    r.p.bands = { 1.0, 1.0, 1.0 };
    auto out = r.run (0.6, [] (long long i) { return sine (i, 1000, 0.1f); });
    const double d = gainToDb (rms (out, 14400) / (0.1 / std::sqrt (2.0)));
    CHECK (std::abs (d - 6.0) < 1.0, "ISOLATOR full boost %.1f dB, expected +6", d);
}

static void testIsolateModesStable()
{
    for (int m = 1; m <= 4; ++m)
        for (double k : { -1.0, -0.4, 0.4, 1.0 })
        {
            Rig r;
            r.p.isolate = (IsolateMode) m;
            r.p.bands = { k, k, k };
            auto out = r.run (2.0, [] (long long i) { return loop (i, 124); });
            CHECK (finite (out), "%s at %.1f blew up", isolateName ((IsolateMode) m), k);
        }
}

static void testTransGateChops()
{
    Rig r;
    r.p.isolate = IsolateMode::TransRoll;
    r.p.bands = { -0.6, -0.6, -0.6 };   // 1/4 beat chops
    auto out = r.run (2.0, [] (long long i) { return sine (i, 1000); });
    // 1/4 beat at 120 BPM = 125 ms; second half of each chop is silent
    int silentWindows = 0, loudWindows = 0;
    const int win = (int) (SR * 0.125);
    for (int w = 4; w < 14; ++w)
    {
        const double first = rms (out, (size_t) (w * win + win / 10), (size_t) (w * win + win * 4 / 10));
        const double second = rms (out, (size_t) (w * win + win * 6 / 10), (size_t) (w * win + win * 9 / 10));
        if (first > 0.1) ++loudWindows;
        if (second < 0.01) ++silentWindows;
    }
    CHECK (loudWindows >= 9 && silentWindows >= 9, "TRANS chop pattern wrong (%d loud, %d silent)", loudWindows, silentWindows);
}

static void testXPadOneShotsAndRepeats()
{
    for (int d = 0; d < kNumDrums; ++d)
    {
        Rig r;
        r.run (0.05, [] (long long) { return 0.0f; });
        r.e.handleEvent ({ EventType::Hit, d }, 0);
        auto out = r.run (0.25, [] (long long) { return 0.0f; });
        CHECK (rms (out) > 0.01, "%s one-shot is silent", xsoundName ((XSound) d));
        CHECK (finite (out), "%s one-shot not finite", xsoundName ((XSound) d));
    }
    // strip touched on 1/4 beat with HI HAT: 8 hits per second at 120 BPM
    Rig r;
    r.p.xsound = XSound::HiHat;
    r.p.xPos = 0.3;   // zone 1 = 1/4
    r.p.xTouch = true;
    auto out = r.run (1.0, [] (long long) { return 0.0f; });
    double peak = 0;
    for (float v : out) peak = std::max (peak, (double) std::abs (v));
    int onsets = 0;
    double env = 0;
    bool above = false;
    for (float v : out)
    {
        env = std::max ((double) std::abs (v), env * 0.998);
        if (! above && env > 0.5 * peak) { ++onsets; above = true; }
        if (above && env < 0.1 * peak) above = false;
    }
    CHECK (onsets >= 7 && onsets <= 9, "1/4-beat hat repeat gave %d hits in 1 s, expected 8", onsets);
}

static void testHoldLatches()
{
    Rig r;
    r.p.xsound = XSound::HiHat;
    r.p.hold = true;
    r.p.xTouch = true;
    r.run (0.1, [] (long long) { return 0.0f; });
    r.p.xTouch = false;   // let go; HOLD keeps it running
    auto out = r.run (1.0, [] (long long) { return 0.0f; });
    CHECK (rms (out) > 0.005, "HOLD didn't keep the repeat running");
    r.p.hold = false;
    r.run (0.3, [] (long long) { return 0.0f; });
    auto after = r.run (0.5, [] (long long) { return 0.0f; });
    CHECK (rms (after) < 1e-3, "turning HOLD off didn't stop the repeat (%.4f)", rms (after));
}

static void testRollLoopsInput()
{
    Rig r;
    r.p.xsound = XSound::Roll;
    r.p.xPos = 0.5;     // zone 2 = 1/2 beat = 250 ms
    r.p.xLevel = 1.0;
    r.p.xTouch = true;
    // input: a ramp that never repeats; while rolling the output must repeat every 250 ms
    auto out = r.run (1.5, [] (long long i) { return (float) std::sin ((double) i * (double) i * 1e-9); });
    const size_t L = (size_t) (SR * 0.25);
    double err = 0;
    for (size_t i = L * 2; i < L * 4; ++i) err += std::abs (out[i] - out[i + L]);
    err /= (double) (2 * L);
    CHECK (err < 0.01, "ROLL output doesn't repeat every 1/2 beat (mean diff %.4f)", err);
}

static void testOverdubRecordsLoop()
{
    Rig r;
    r.host.ppq = 0;
    r.e.handleEvent ({ EventType::Overdub, 0 }, 0);
    r.run (0.01, [] (long long) { return 0.0f; });
    r.e.handleEvent ({ EventType::Hit, 0 }, 0);   // kick near beat 0
    r.run (2.0, [] (long long) { return 0.0f; });   // one full 4-beat loop at 120 BPM
    const int pattern = r.e.getStatus().pattern[0].load();
    CHECK (pattern & 1, "overdub didn't record the kick on step 1 (pattern %x)", pattern);
    auto out = r.run (0.3, [] (long long) { return 0.0f; });   // the loop comes round and plays it
    CHECK (rms (out) > 0.01, "overdub loop didn't play the kick back");
    // DELETE erases that sound
    r.e.handleEvent ({ EventType::Delete, 0 }, 0);
    r.run (0.01, [] (long long) { return 0.0f; });
    CHECK (r.e.getStatus().pattern[0].load() == 0, "DELETE didn't erase the kick");
    // OVERDUB again stops and erases
    r.e.handleEvent ({ EventType::Hit, 1 }, 0);
    r.e.handleEvent ({ EventType::Overdub, 0 }, 0);
    r.run (0.01, [] (long long) { return 0.0f; });
    CHECK (! r.e.getStatus().overdubOn.load() && r.e.getStatus().pattern[1].load() == 0, "OVERDUB off didn't erase the loop");
}

static void testReleaseFx()
{
    for (int t = 0; t < 3; ++t)
    {
        Rig r;
        r.p.release = (ReleaseType) t;
        r.run (1.0, [] (long long i) { return loop (i, 120); });
        r.p.lever = 1.0;
        auto pulled = r.run (1.0, [] (long long i) { return loop (i, 120); });
        CHECK (finite (pulled), "%s not finite", releaseName ((ReleaseType) t));
        CHECK (r.e.getStatus().releaseEngaged.load(), "%s didn't engage", releaseName ((ReleaseType) t));
        r.p.lever = 0.0;
        r.run (0.5, [] (long long i) { return loop (i, 120); });
        CHECK (r.e.getStatus().releaseCount.load() == 1, "%s release not counted", releaseName ((ReleaseType) t));
        // the track is back at full level afterwards
        auto back = r.run (1.0, [] (long long i) { return loop (i, 120); });
        Rig ref;
        auto dry = ref.run (3.5, [] (long long i) { return loop (i, 120); });
        const double d = gainToDb (rms (back) / rms (dry, dry.size() - back.size()));
        CHECK (std::abs (d) < 1.5, "%s: track came back at %.1f dB", releaseName ((ReleaseType) t), d);
    }
    // vinyl brake fully pulled ends up silent (record stopped)
    Rig r;
    r.p.release = ReleaseType::VinylBrake;
    r.run (0.5, [] (long long i) { return sine (i, 440); });
    r.p.lever = 1.0;
    auto out = r.run (1.5, [] (long long i) { return sine (i, 440); });
    CHECK (rms (out, out.size() - 9600) < 0.01, "VINYL BRAKE fully pulled should stop the record (rms %.4f)", rms (out, out.size() - 9600));
}

static void testTapTempo()
{
    Rig r;
    r.host.hasTempo = false;
    r.p.bpmMode = BpmMode::Tap;
    for (int i = 0; i < 4; ++i) r.e.handleEvent ({ EventType::Tap, 0 }, i * 0.5);
    r.p.tapBpm = r.e.getStatus().tappedBpm.load();
    r.run (0.05, [] (long long) { return 0.0f; });
    CHECK (std::abs (r.e.getStatus().bpm.load() - 120.0f) < 0.5f, "TAP at 0.5 s gave %.2f BPM", r.e.getStatus().bpm.load());
}

static void testAutoBpm()
{
    for (double bpm : { 90.0, 124.0, 128.0, 140.0, 174.0 })
    {
        Rig r;
        r.host.hasTempo = false;
        r.p.bpmMode = BpmMode::Auto;
        r.run (8.0, [bpm] (long long i) { return loop (i, bpm); });
        const float got = r.e.getStatus().bpm.load();
        CHECK (std::abs (got - bpm) < 1.0, "AUTO BPM found %.2f for a %.0f BPM loop", got, bpm);
    }
}

static void testHostTempoWins()
{
    Rig r;
    r.host.bpm = 133;
    r.p.bpmMode = BpmMode::Tap;
    r.p.tapBpm = 90;
    r.run (0.05, [] (long long) { return 0.0f; });
    CHECK (std::abs (r.e.getStatus().bpm.load() - 133.0f) < 0.01f, "host tempo ignored");
    CHECK (r.e.getStatus().bpmSource.load() == 2, "source should be host");
}

static void testPresetsKeepKnobsAtRest()
{
    for (auto& pr : factoryPresets())
    {
        CHECK (pr.p.sceneAmount == 0 && pr.p.lever == 0 && ! pr.p.xTouch, "preset %s moves a performance control", pr.name);
        for (double b : pr.p.bands) CHECK (b == 0, "preset %s turns an isolate knob", pr.name);
    }
    CHECK (factoryPresets().size() >= 12, "only %d presets", (int) factoryPresets().size());
}

static void testSampleRates()
{
    for (double sr : { 44100.0, 96000.0 })
    {
        Engine e;
        e.prepare (sr, 512);
        Params p;
        p.scene = SceneType::SpiralUp; p.sceneAmount = 0.8;
        p.isolate = IsolateMode::CutAdd; p.bands = { -0.5, 0.5, 0.9 };
        p.xsound = XSound::Snare; p.xTouch = true;
        e.setParams (p);
        HostInfo h;
        std::vector<float> l (512), r (512);
        bool ok = true;
        for (int b = 0; b < (int) (sr * 2 / 512); ++b)
        {
            for (int i = 0; i < 512; ++i) l[(size_t) i] = r[(size_t) i] = 0.3f * (float) std::sin (b * 512 + i);
            float* ptr[2] = { l.data(), r.data() };
            e.process (ptr, 2, ptr, 2, 512, h);
            for (float v : l) ok = ok && std::isfinite (v) && std::abs (v) < 20;
        }
        CHECK (ok, "unstable at %.0f Hz", sr);
    }
}

int main()
{
    testBypassIsTransparent();
    testSceneKnobAtZeroIsDry();
    testSceneEffectsAreStable();
    testEchoRepeatsAtTempo();
    testFilterEchoSweeps();
    testNoiseIgnoresSource();
    testSourceOffBypassesEffects();
    testIsolatorKillsBands();
    testIsolateModesStable();
    testTransGateChops();
    testXPadOneShotsAndRepeats();
    testHoldLatches();
    testRollLoopsInput();
    testOverdubRecordsLoop();
    testReleaseFx();
    testTapTempo();
    testAutoBpm();
    testHostTempoWins();
    testPresetsKeepKnobsAtRest();
    testSampleRates();
    if (failures == 0) std::printf ("All engine tests passed\n");
    else std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
