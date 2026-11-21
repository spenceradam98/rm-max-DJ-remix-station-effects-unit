// Every control on the Scene Station panel, as plain values the engine reads once per block.
#pragma once

#include <array>

namespace ss
{
enum class SceneType { Off = 0, BpfEcho, Echo, Noise, SpiralUp, ReverbUp, HpfEcho, LpfEcho, CrushEcho, SpiralDown, ReverbDown };
constexpr int kNumScenes = 10;   // excluding Off
const char* sceneName (SceneType);
inline bool isBuildUp (SceneType s) { return s >= SceneType::BpfEcho && s <= SceneType::ReverbUp; }

enum class IsolateMode { Off = 0, Isolator, CutAdd, TransRoll, GateDrive };
const char* isolateName (IsolateMode);

enum class XSound { Kick = 0, Snare, Clap, HiHat, Roll };
constexpr int kNumDrums = 4;   // Kick..HiHat
const char* xsoundName (XSound);

enum class ReleaseType { VinylBrake = 0, Echo, BackSpin };
const char* releaseName (ReleaseType);

enum class BpmMode { Auto = 0, Tap };

// X-PAD strip beat values, left to right.
constexpr int kNumXPadZones = 5;
constexpr std::array<double, kNumXPadZones> kXPadBeats { 0.125, 0.25, 0.5, 1.0, 2.0 };
const char* xpadZoneName (int zone);
inline int xpadZone (double pos) { const int z = (int) (pos * kNumXPadZones); return z < 0 ? 0 : (z >= kNumXPadZones ? kNumXPadZones - 1 : z); }

// SUB PARAMETER 1 picks the echo time from this list (in beats).
constexpr int kNumEchoTimes = 9;
constexpr std::array<double, kNumEchoTimes> kEchoBeats { 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 3, 3.0 / 8, 1.0 / 2, 3.0 / 4, 1.0, 2.0 };
const char* echoTimeName (int index);
inline int echoTimeIndex (double sub1) { const int i = (int) (sub1 * (kNumEchoTimes - 1) + 0.5); return i < 0 ? 0 : (i >= kNumEchoTimes ? kNumEchoTimes - 1 : i); }

struct Params
{
    // levels
    double inputDb = 0, outputDb = 0;
    bool masterConnection = false;   // CONNECTION: false = SEND/RETURN (-10 dB), true = MASTER (+4 dB)

    // BPM
    BpmMode bpmMode = BpmMode::Auto;
    double tapBpm = 120;             // last tapped / nudged tempo (TAP mode)
    bool quantize = true;
    bool followHost = true;          // host tempo and beat position win when the host provides them

    // FX SOURCE
    bool srcInput = true, srcXPad = true;

    // SCENE FX
    SceneType scene = SceneType::Off;
    double sceneAmount = 0;          // the big knob; 0 = dry
    double sub1 = 0.625, sub2 = 0.5;

    // ISOLATE FX
    IsolateMode isolate = IsolateMode::Off;
    std::array<double, 3> bands { 0, 0, 0 };   // LOW, MID, HI in -1..1, 0 = no effect

    // X-PAD FX
    XSound xsound = XSound::Kick;
    bool xTouch = false;             // finger on the strip
    double xPos = 0.5;               // strip position 0..1
    bool hold = false;
    double pitch = 0;                // -1..1 = -12..+12 semitones
    double xLevel = 0.8;

    // RELEASE FX
    ReleaseType release = ReleaseType::VinylBrake;
    double lever = 0;                // 0 = rest, 1 = pulled fully
};
} // namespace ss
