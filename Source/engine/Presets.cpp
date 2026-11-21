#include "Presets.h"

namespace ss
{
const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list = [] {
        std::vector<Preset> v;
        auto add = [&] (const char* name, const char* cat, auto fn) { Params p; fn (p); v.push_back ({ name, cat, p }); };

        add ("Default", "Setting", [] (Params&) {});
        add ("Peak-Time Build", "Build-up", [] (Params& p) { p.scene = SceneType::ReverbUp; p.sub1 = 0.85; p.sub2 = 0.8; p.isolate = IsolateMode::Isolator; p.xsound = XSound::Snare; p.xPos = 0.1; });
        add ("Snare Roll Riser", "Build-up", [] (Params& p) { p.scene = SceneType::HpfEcho; p.sub1 = 0.25; p.sub2 = 0.1; p.xsound = XSound::Snare; p.xPos = 0.3; p.pitch = 0.15; });
        add ("White Noise Sweep", "Build-up", [] (Params& p) { p.scene = SceneType::Noise; p.sub1 = 0.8; p.sub2 = 0.3; p.release = ReleaseType::Echo; });
        add ("Spiral Staircase", "Build-up", [] (Params& p) { p.scene = SceneType::SpiralUp; p.sub1 = 0.625; p.sub2 = 0.35; p.release = ReleaseType::BackSpin; });
        add ("Band-Pass Tease", "Build-up", [] (Params& p) { p.scene = SceneType::BpfEcho; p.sub1 = 0.5; p.sub2 = 0.45; p.isolate = IsolateMode::TransRoll; });
        add ("Dub Breakdown", "Break-down", [] (Params& p) { p.scene = SceneType::Echo; p.sub1 = 0.75; p.sub2 = 0.3; p.isolate = IsolateMode::CutAdd; p.release = ReleaseType::Echo; });
        add ("Underwater Drop", "Break-down", [] (Params& p) { p.scene = SceneType::LpfEcho; p.sub1 = 0.625; p.sub2 = 0.2; p.isolate = IsolateMode::Isolator; p.release = ReleaseType::VinylBrake; });
        add ("Bitcrushed Fade", "Break-down", [] (Params& p) { p.scene = SceneType::CrushEcho; p.sub1 = 0.5; p.sub2 = 0.5; p.isolate = IsolateMode::GateDrive; });
        add ("Spiral Down Wind-Off", "Break-down", [] (Params& p) { p.scene = SceneType::SpiralDown; p.sub1 = 0.75; p.sub2 = 0.5; p.release = ReleaseType::VinylBrake; });
        add ("Cathedral Out", "Break-down", [] (Params& p) { p.scene = SceneType::ReverbDown; p.sub1 = 1.0; p.sub2 = 0.35; p.release = ReleaseType::Echo; });
        add ("Kick Drill", "X-Pad", [] (Params& p) { p.xsound = XSound::Kick; p.xPos = 0.5; p.isolate = IsolateMode::CutAdd; });
        add ("Hat Shuffle", "X-Pad", [] (Params& p) { p.xsound = XSound::HiHat; p.xPos = 0.3; p.pitch = 0.1; p.xLevel = 0.6; });
        add ("Clap Stutter", "X-Pad", [] (Params& p) { p.xsound = XSound::Clap; p.xPos = 0.1; p.scene = SceneType::Echo; p.sub1 = 0.375; });
        add ("Beat Roll", "X-Pad", [] (Params& p) { p.xsound = XSound::Roll; p.xPos = 0.5; p.xLevel = 1.0; p.isolate = IsolateMode::TransRoll; });
        add ("Low Tuned Kit", "X-Pad", [] (Params& p) { p.xsound = XSound::Kick; p.pitch = -0.35; p.srcXPad = false; });
        add ("Tap Tempo Booth", "Setting", [] (Params& p) { p.bpmMode = BpmMode::Tap; p.quantize = true; });
        add ("Free Run (No Quantize)", "Setting", [] (Params& p) { p.quantize = false; });
        return v;
    }();
    return list;
}
} // namespace ss
