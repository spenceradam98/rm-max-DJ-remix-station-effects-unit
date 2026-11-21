// BPM section: AUTO detection from the input, TAP tempo, NUDGE, and the beat clock every
// tempo-synced effect reads. Host tempo and position take over when the host provides them.
#pragma once

#include <vector>

namespace ss
{
struct HostInfo
{
    bool hasTempo = false;
    double bpm = 120;
    bool playing = false;
    bool hasPosition = false;
    double ppq = 0;                  // beat position at the start of the block
};

// Onset-envelope autocorrelation tempo detector, 70-180 BPM (the unit's AUTO range).
class BpmDetector
{
public:
    void prepare (double fs);
    void reset();
    void push (double mono);         // one sample
    double bpm() const { return current; }
    bool locked() const { return isLocked; }
    bool failed() const { return hasFailed; }   // no confident tempo in the recent audio

private:
    void analyse();
    double fs = 48000, frameRate = 187.5;
    int hop = 256, hopCount = 0, sinceAnalysis = 0;
    double energy = 0, lastLog = 0, lp1 = 0, lp2 = 0, lpA = 0, envA = 0;
    std::vector<float> onset;
    int onsetPos = 0, filled = 0;
    double current = 120;
    bool isLocked = false, hasFailed = false;
};

class Tempo
{
public:
    void prepare (double fs);
    void reset();

    // Once per block, before process.
    void beginBlock (const HostInfo& host, int bpmModeTap, double tapBpm, bool followHost);
    void tap (double nowSeconds);                 // TAP pressed (timestamp in seconds)
    double tappedBpm() const { return tapped; }
    void setNudge (int dir) { nudgeDir = dir; }  // -1, 0, +1 while NUDGE is held

    // Per sample: feed the input (for AUTO) and advance the clock.
    void tick (double mono);

    double bpm() const { return curBpm; }
    double beat() const { return beatPos; }                  // running beat count
    double samplesPerBeat() const { return fs * 60.0 / curBpm; }
    // True on the sample where the beat position crosses a multiple of `division` beats.
    bool crossed (double division) const;
    int source() const { return src; }                       // 0 = auto, 1 = tap, 2 = host
    bool autoFailed() const { return detector.failed() && src == 0; }

private:
    double fs = 48000;
    BpmDetector detector;
    double curBpm = 120, beatPos = 0, prevBeat = -1e-9, tapped = 120;
    int src = 0, nudgeDir = 0;
    bool hostDriven = false;
    double hostPpq = 0, hostSamples = 0;
    std::vector<double> taps;
};
} // namespace ss
