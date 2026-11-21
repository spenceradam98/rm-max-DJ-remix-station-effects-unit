// Renders a short demo of each section to a WAV file, from a synthetic 124 BPM loop.
// Engine only (no JUCE). Build: c++ -O2 -std=c++17 -ISource/engine tools/RenderDemo.cpp Source/engine/*.cpp -o render_demo
// Usage: render_demo out.wav
#include "Engine.h"
#include <cstdio>
#include <cstdint>
#include <functional>
#include <vector>

using namespace ss;

static const double SR = 48000, BPM = 124;

static float loopSample (long long i)
{
    const double spb = SR * 60.0 / BPM;
    const double t = std::fmod ((double) i, spb) / SR;
    const double kick = std::sin (2 * kPi * (50 + 90 * std::exp (-t / 0.03)) * t) * std::exp (-t / 0.18);
    const double th = std::fmod ((double) i + spb * 0.5, spb) / SR;
    static uint32_t s = 1;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    const double hat = ((double) (int32_t) s / 2147483648.0) * std::exp (-th / 0.03);
    const int bar = (int) ((double) i / (spb * 4)) % 4;
    static const double roots[4] = { 55.0, 55.0, 65.41, 49.0 };
    const double beatPh = std::fmod ((double) i, spb / 2) / (spb / 2);
    const double bass = std::sin (2 * kPi * roots[bar] * (double) i / SR) * (beatPh < 0.7 ? 1.0 : 0.2);
    const double chord = 0.08 * (std::sin (2 * kPi * roots[bar] * 4 * (double) i / SR) + std::sin (2 * kPi * roots[bar] * 5 * (double) i / SR)
                                + std::sin (2 * kPi * roots[bar] * 6 * (double) i / SR));
    return (float) (0.55 * kick + 0.12 * hat + 0.22 * bass + chord);
}

int main (int argc, char** argv)
{
    const char* path = argc > 1 ? argv[1] : "scene-station-demo.wav";
    Engine e;
    e.prepare (SR, 256);
    HostInfo host;
    host.hasTempo = true; host.bpm = BPM; host.playing = true; host.hasPosition = true;
    std::vector<int16_t> pcm;
    long long pos = 0;
    const double bar = 4 * 60.0 / BPM;

    struct Segment { double bars; std::function<void (Params&, double)> fn; };   // fn gets 0..1 progress
    std::vector<Segment> segs = {
        { 2, [] (Params&, double) {} },
        { 4, [] (Params& p, double x) { p.scene = SceneType::HpfEcho; p.sceneAmount = x; p.sub1 = 0.625; } },
        { 2, [] (Params&, double) {} },
        { 4, [] (Params& p, double x) { p.scene = SceneType::ReverbUp; p.sceneAmount = x; p.sub1 = 0.9; p.sub2 = 0.8; } },
        { 4, [] (Params& p, double x) { p.scene = SceneType::SpiralUp; p.sceneAmount = 0.3 + 0.7 * x; p.sub2 = 0.4; } },
        { 4, [] (Params& p, double x) { p.scene = SceneType::Noise; p.sceneAmount = x; p.sub1 = 0.8; } },
        { 2, [] (Params&, double) {} },
        { 4, [] (Params& p, double x) { p.isolate = IsolateMode::Isolator; p.bands = { -x, 0, -x * 0.5 }; } },
        { 4, [] (Params& p, double x) { p.isolate = IsolateMode::TransRoll; p.bands = { 0, -0.6, x > 0.5 ? 0.8 : -0.9 }; } },
        { 4, [] (Params& p, double x) { p.xsound = XSound::Snare; p.xTouch = true; p.xPos = x < 0.5 ? 0.5 : (x < 0.75 ? 0.3 : 0.1); p.scene = SceneType::Echo; p.sceneAmount = 0.25; } },
        { 2, [] (Params& p, double) { p.xsound = XSound::Roll; p.xTouch = true; p.xPos = 0.3; p.xLevel = 1.0; } },
        { 2, [] (Params&, double) {} },
        { 2, [] (Params& p, double x) { p.release = ReleaseType::Echo; p.lever = x < 0.6 ? 1.0 : 0.0; } },
        { 2, [] (Params& p, double x) { p.release = ReleaseType::VinylBrake; p.lever = x < 0.6 ? std::min (1.0, x * 2.0) : 0.0; } },
        { 2, [] (Params& p, double x) { p.release = ReleaseType::BackSpin; p.lever = x > 0.4 && x < 0.8 ? 0.7 : 0.0; } },
        { 2, [] (Params&, double) {} },
    };

    float buf[2][256];
    for (auto& sg : segs)
    {
        const long long len = (long long) (sg.bars * bar * SR);
        for (long long d = 0; d < len; d += 256)
        {
            Params p;
            sg.fn (p, (double) d / (double) len);
            e.setParams (p);
            const int n = (int) std::min<long long> (256, len - d);
            for (int i = 0; i < n; ++i) buf[0][i] = buf[1][i] = loopSample (pos + i);
            float* ptr[2] = { buf[0], buf[1] };
            e.process (ptr, 2, ptr, 2, n, host);
            host.ppq += n * BPM / 60.0 / SR;
            pos += n;
            for (int i = 0; i < n; ++i)
                for (int c = 0; c < 2; ++c)
                    pcm.push_back ((int16_t) std::lround (std::max (-1.0f, std::min (1.0f, buf[c][i] * 0.7f)) * 32767));
        }
    }

    FILE* f = std::fopen (path, "wb");
    if (! f) return 1;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const uint32_t dataBytes = (uint32_t) (pcm.size() * 2);
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + dataBytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 ((uint32_t) SR); u32 ((uint32_t) SR * 4); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (dataBytes);
    std::fwrite (pcm.data(), 2, pcm.size(), f);
    std::fclose (f);
    std::printf ("wrote %s (%.1f s)\n", path, (double) pos / SR);
    return 0;
}
