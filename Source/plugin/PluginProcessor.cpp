#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace
{
StringArray sceneChoices()
{
    StringArray s;
    for (int i = 0; i <= ss::kNumScenes; ++i) s.add (ss::sceneName ((ss::SceneType) i));
    return s;
}
StringArray isolateChoices()
{
    StringArray s;
    for (int i = 0; i <= 4; ++i) s.add (ss::isolateName ((ss::IsolateMode) i));
    return s;
}
StringArray xsoundChoices()
{
    StringArray s;
    for (int i = 0; i <= ss::kNumDrums; ++i) s.add (ss::xsoundName ((ss::XSound) i));
    return s;
}
double nowSeconds() { return Time::getMillisecondCounterHiRes() * 0.001; }

// The unit's MIDI map: CC numbers for the knobs and lever, note numbers for the buttons.
enum MidiNote
{
    nQuantize = 0, nAuto, nTap, nNudgeDown, nNudgeUp, nSrcInput, nSrcXPad,
    nIsolator, nCutAdd, nTransRoll, nGateDrive,
    nBank, nRoll, nKick, nSnare, nClap, nHiHat, nOverdub, nHold, nXPadTouch,
    nSceneFirst = 20,                 // 20..29 = the ten SCENE FX buttons
    nReleaseFirst = 30                // 30..32 = VINYL BRAKE, ECHO, BACK SPIN
};
enum MidiCc { ccOutput = 0, ccLow, ccMid, ccHi, ccXLevel, ccPitch, ccXPos, ccScene, ccSub1, ccSub2, ccLever };
}

AudioProcessorValueTreeState::ParameterLayout SceneStationProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto db = [] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; };
    auto pct = [] (float v, int) { return String (v * 100.0f, 0) + "%"; };
    auto bip = [] (float v, int) { return std::abs (v) < 0.03f ? String ("0") : (v > 0 ? "+" : "") + String (v * 100.0f, 0); };
    auto flt = [&] (const char* id, const char* name, float lo, float hi, float def, std::function<String (float, int)> fn)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.001f), def,
                                                            AudioParameterFloatAttributes().withStringFromValueFunction (std::move (fn))));
    };
    auto boolean = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto choice = [&] (const char* id, const char* name, const StringArray& c, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def));
    };

    // levels
    flt ("input", "Input Level", -24, 12, 0, db);
    flt ("output", "Output Level", -24, 12, 0, db);
    choice ("connection", "Connection", { "SEND/RETURN (-10 dB)", "MASTER (+4 dB)" }, 0);
    // BPM
    choice ("bpmMode", "BPM Mode", { "AUTO", "TAP" }, 0);
    flt ("tapBpm", "Tap BPM", 40, 250, 120, [] (float v, int) { return String (v, 1) + " BPM"; });
    boolean ("quantize", "Quantize", true);
    boolean ("followHost", "Follow Host Tempo", true);
    // FX SOURCE
    boolean ("srcInput", "FX Source Input", true);
    boolean ("srcXPad", "FX Source X-Pad", true);
    // SCENE FX
    choice ("scene", "Scene FX", sceneChoices(), 0);
    flt ("sceneAmt", "Scene FX Knob", 0, 1, 0, pct);
    flt ("sub1", "Sub Parameter 1", 0, 1, 0.625f, pct);
    flt ("sub2", "Sub Parameter 2", 0, 1, 0.5f, pct);
    // ISOLATE FX
    choice ("isolate", "Isolate FX", isolateChoices(), 0);
    flt ("isoLow", "Isolate Low", -1, 1, 0, bip);
    flt ("isoMid", "Isolate Mid", -1, 1, 0, bip);
    flt ("isoHi", "Isolate Hi", -1, 1, 0, bip);
    // X-PAD FX
    choice ("xsound", "X-Pad Sound", xsoundChoices(), 0);
    boolean ("xTouch", "X-Pad Touch", false);
    flt ("xPos", "X-Pad Position", 0, 1, 0.5f, [] (float v, int) { return String (ss::xpadZoneName (ss::xpadZone (v))); });
    boolean ("hold", "Hold (Mute)", false);
    flt ("pitch", "X-Pad Pitch", -12, 12, 0, [] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " st"; });
    flt ("xLevel", "X-Pad Level", 0, 1, 0.8f, pct);
    // RELEASE FX
    choice ("release", "Release FX", { "VINYL BRAKE", "ECHO", "BACK SPIN" }, 0);
    flt ("lever", "Release Lever", 0, 1, 0, pct);
    // MIDI
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "midiCh", 1 }, "MIDI Channel", 0, 16, 1,
                                                      AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 0 ? String ("Omni") : String (v); })));
    return { p.begin(), p.end() };
}

SceneStationProcessor::SceneStationProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SceneStation", createLayout())
{
    formats.registerBasicFormats();
    startTimerHz (30);
}

SceneStationProcessor::~SceneStationProcessor() { stopTimer(); }

bool SceneStationProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet(), in = layouts.getMainInputChannelSet();
    const bool okOut = out == AudioChannelSet::mono() || out == AudioChannelSet::stereo();
    const bool okIn = in == AudioChannelSet::mono() || in == AudioChannelSet::stereo() || in.isDisabled();
    return okOut && okIn;
}

void SceneStationProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate, samplesPerBlock);
    const SpinLock::ScopedLockType sl (sampleLock);
    for (int d = 0; d < ss::kNumDrums; ++d) engine.setSample (d, liveSamples[(size_t) d]);
}

ss::Params SceneStationProcessor::readParams() const
{
    auto v = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    auto b = [&] (const char* id) { return v (id) > 0.5; };
    ss::Params p;
    p.inputDb = v ("input");
    p.outputDb = v ("output");
    p.masterConnection = (int) v ("connection") == 1;
    p.bpmMode = (ss::BpmMode) (int) v ("bpmMode");
    p.tapBpm = v ("tapBpm");
    p.quantize = b ("quantize");
    p.followHost = b ("followHost");
    p.srcInput = b ("srcInput");
    p.srcXPad = b ("srcXPad");
    p.scene = (ss::SceneType) (int) v ("scene");
    p.sceneAmount = v ("sceneAmt");
    p.sub1 = v ("sub1");
    p.sub2 = v ("sub2");
    p.isolate = (ss::IsolateMode) (int) v ("isolate");
    p.bands = { v ("isoLow"), v ("isoMid"), v ("isoHi") };
    p.xsound = (ss::XSound) (int) v ("xsound");
    p.xTouch = b ("xTouch");
    p.xPos = v ("xPos");
    p.hold = b ("hold");
    p.pitch = v ("pitch") / 12.0;
    p.xLevel = v ("xLevel");
    p.release = (ss::ReleaseType) (int) v ("release");
    p.lever = v ("lever");
    return p;
}

void SceneStationProcessor::setParam (const String& id, float value)
{
    if (auto* prm = apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

void SceneStationProcessor::toggleParam (const String& id) { setParam (id, getParam (id) > 0.5f ? 0.0f : 1.0f); }

void SceneStationProcessor::postEvent (ss::EventType type, int arg)
{
    const auto scope = fifo.write (1);
    if (scope.blockSize1 > 0) events[(size_t) scope.startIndex1] = { type, arg };
    else if (scope.blockSize2 > 0) events[(size_t) scope.startIndex2] = { type, arg };
    clockSeconds.store (nowSeconds());
}

// ---------------------------------------------------------------- MIDI
void SceneStationProcessor::handleMidiNote (int note, bool on, int)
{
    // GM drum notes also play the pads, so a keyboard or drum track can fire them
    if (on)
    {
        if (note == 36) { engine.handleEvent ({ ss::EventType::Hit, 0 }, nowSeconds()); return; }
        if (note == 38) { engine.handleEvent ({ ss::EventType::Hit, 1 }, nowSeconds()); return; }
        if (note == 39) { engine.handleEvent ({ ss::EventType::Hit, 2 }, nowSeconds()); return; }
        if (note == 42) { engine.handleEvent ({ ss::EventType::Hit, 3 }, nowSeconds()); return; }
    }
    if (note == nNudgeDown || note == nNudgeUp) { engine.handleEvent ({ ss::EventType::Nudge, on ? (note == nNudgeUp ? 1 : -1) : 0 }, 0); return; }
    if (note == nXPadTouch) { setParam ("xTouch", on ? 1.0f : 0.0f); return; }
    if (! on) return;

    if (note == nQuantize) toggleParam ("quantize");
    else if (note == nAuto) setParam ("bpmMode", getParam ("bpmMode") > 0.5f ? 0.0f : 1.0f);
    else if (note == nTap)
    {
        engine.handleEvent ({ ss::EventType::Tap, 0 }, nowSeconds());
        setParam ("bpmMode", 1.0f);
        setParam ("tapBpm", engine.getStatus().tappedBpm.load());
    }
    else if (note == nSrcInput) toggleParam ("srcInput");
    else if (note == nSrcXPad) toggleParam ("srcXPad");
    else if (note >= nIsolator && note <= nGateDrive)
    {
        const int m = note - nIsolator + 1;
        setParam ("isolate", (int) getParam ("isolate") == m ? 0.0f : (float) m);
    }
    else if (note == nRoll) setParam ("xsound", (float) ss::XSound::Roll);
    else if (note >= nKick && note <= nHiHat)
    {
        const int d = note - nKick;
        setParam ("xsound", (float) d);
        engine.handleEvent ({ ss::EventType::Hit, d }, nowSeconds());
    }
    else if (note == nOverdub) engine.handleEvent ({ ss::EventType::Overdub, 0 }, 0);
    else if (note == nHold) toggleParam ("hold");
    else if (note >= nSceneFirst && note < nSceneFirst + ss::kNumScenes)
    {
        const int s = note - nSceneFirst + 1;
        setParam ("scene", (int) getParam ("scene") == s ? 0.0f : (float) s);
    }
    else if (note >= nReleaseFirst && note < nReleaseFirst + 3) setParam ("release", (float) (note - nReleaseFirst));
}

void SceneStationProcessor::handleMidiCc (int cc, int value)
{
    const float u = (float) value / 127.0f;
    const float bipolar = value == 64 ? 0.0f : jlimit (-1.0f, 1.0f, (float) (value - 64) / 63.0f);
    switch (cc)
    {
        case ccOutput: setParam ("output", jmap (u, -24.0f, 12.0f)); break;
        case ccLow:    setParam ("isoLow", bipolar); break;
        case ccMid:    setParam ("isoMid", bipolar); break;
        case ccHi:     setParam ("isoHi", bipolar); break;
        case ccXLevel: setParam ("xLevel", u); break;
        case ccPitch:  setParam ("pitch", bipolar * 12.0f); break;
        case ccXPos:   setParam ("xPos", u); break;
        case ccScene:  setParam ("sceneAmt", u); break;
        case ccSub1:   setParam ("sub1", u); break;
        case ccSub2:   setParam ("sub2", u); break;
        case ccLever:  setParam ("lever", u); break;
        default: break;
    }
}

void SceneStationProcessor::handleMidi (const MidiBuffer& midi)
{
    const int ch = (int) getParam ("midiCh");
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (ch != 0 && m.getChannel() != ch) continue;
        if (m.isNoteOn()) handleMidiNote (m.getNoteNumber(), true, m.getVelocity());
        else if (m.isNoteOff()) handleMidiNote (m.getNoteNumber(), false, 0);
        else if (m.isController()) handleMidiCc (m.getControllerNumber(), m.getControllerValue());
    }
}

// ---------------------------------------------------------------- audio
void SceneStationProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;

    // new BANK samples
    {
        const SpinLock::ScopedTryLockType tl (sampleLock);
        if (tl.isLocked())
            for (int d = 0; d < ss::kNumDrums; ++d)
                if (samplePending[(size_t) d]) { engine.setSample (d, pendingSamples[(size_t) d]); samplePending[(size_t) d] = false; }
    }

    handleMidi (midi);
    // UI button events
    {
        const auto scope = fifo.read (fifo.getNumReady());
        const double t = clockSeconds.load();
        for (int i = 0; i < scope.blockSize1; ++i) engine.handleEvent (events[(size_t) (scope.startIndex1 + i)], t);
        for (int i = 0; i < scope.blockSize2; ++i) engine.handleEvent (events[(size_t) (scope.startIndex2 + i)], t);
    }

    ss::HostInfo host;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) { host.hasTempo = true; host.bpm = *bpm; }
            host.playing = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) { host.hasPosition = true; host.ppq = *ppq; }
        }

    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    for (int c = inCh; c < outCh; ++c) buffer.clear (c, 0, buffer.getNumSamples());
    engine.setParams (readParams());
    engine.process (buffer.getArrayOfReadPointers(), inCh, buffer.getArrayOfWritePointers(), std::min (outCh, 2), buffer.getNumSamples(), host);
}

void SceneStationProcessor::timerCallback()
{
    // Returning the RELEASE FX lever switches off the SCENE, ISOLATE and X-PAD effects, as on the unit.
    const int rc = engine.getStatus().releaseCount.load();
    if (rc != lastReleaseCount)
    {
        lastReleaseCount = rc;
        setParam ("scene", 0);
        setParam ("isolate", 0);
        setParam ("xTouch", 0);
        setParam ("hold", 0);
    }
    retired.erase (std::remove_if (retired.begin(), retired.end(), [] (const auto& r) { return r.use_count() == 1; }), retired.end());

    // keep the TAP BPM parameter in step with taps made from the UI
    const float tb = engine.getStatus().tappedBpm.load();
    if ((int) getParam ("bpmMode") == 1 && std::abs (tb - getParam ("tapBpm")) > 0.05f) setParam ("tapBpm", tb);
}

// ---------------------------------------------------------------- BANK samples
String SceneStationProcessor::loadSample (int drum, const File& file)
{
    if (drum < 0 || drum >= ss::kNumDrums) return "No such pad";
    std::shared_ptr<const ss::Sample> s;
    if (file != File())
    {
        std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr) return "Not a WAV or AIFF file";
        // the unit allows 16 s per bank; keep each sound to that
        const auto len = (int) std::min<int64> (reader->lengthInSamples, (int64) (reader->sampleRate * 16.0));
        if (len <= 0) return "The file is empty";
        AudioBuffer<float> buf ((int) std::min (2u, reader->numChannels), len);
        reader->read (&buf, 0, len, 0, true, true);
        auto smp = std::make_shared<ss::Sample>();
        smp->rate = reader->sampleRate;
        smp->l.assign (buf.getReadPointer (0), buf.getReadPointer (0) + len);
        if (buf.getNumChannels() > 1) smp->r.assign (buf.getReadPointer (1), buf.getReadPointer (1) + len);
        s = smp;
    }
    {
        const SpinLock::ScopedLockType sl (sampleLock);
        pendingSamples[(size_t) drum] = s;
        samplePending[(size_t) drum] = true;
    }
    // keep the old sample alive until the audio thread has let go of it, so it is never freed there
    if (liveSamples[(size_t) drum] != nullptr) retired.push_back (liveSamples[(size_t) drum]);
    liveSamples[(size_t) drum] = s;
    samplePaths[(size_t) drum] = file == File() ? String() : file.getFullPathName();
    return {};
}

// ---------------------------------------------------------------- programs + state
int SceneStationProcessor::getNumPrograms() { return (int) ss::factoryPresets().size(); }

const String SceneStationProcessor::getProgramName (int index)
{
    const auto& ps = ss::factoryPresets();
    return isPositiveAndBelow (index, (int) ps.size()) ? String (ps[(size_t) index].name) : String();
}

void SceneStationProcessor::setCurrentProgram (int index)
{
    const auto& ps = ss::factoryPresets();
    if (! isPositiveAndBelow (index, (int) ps.size())) return;
    currentProgram = index;
    const auto& p = ps[(size_t) index].p;
    setParam ("bpmMode", (float) (int) p.bpmMode);
    setParam ("quantize", p.quantize ? 1.0f : 0.0f);
    setParam ("srcInput", p.srcInput ? 1.0f : 0.0f);
    setParam ("srcXPad", p.srcXPad ? 1.0f : 0.0f);
    setParam ("scene", (float) (int) p.scene);
    setParam ("sceneAmt", 0);
    setParam ("sub1", (float) p.sub1);
    setParam ("sub2", (float) p.sub2);
    setParam ("isolate", (float) (int) p.isolate);
    for (auto* id : { "isoLow", "isoMid", "isoHi" }) setParam (id, 0);
    setParam ("xsound", (float) (int) p.xsound);
    setParam ("xTouch", 0);
    setParam ("xPos", (float) p.xPos);
    setParam ("hold", 0);
    setParam ("pitch", (float) (p.pitch * 12.0));
    setParam ("xLevel", (float) p.xLevel);
    setParam ("release", (float) (int) p.release);
    setParam ("lever", 0);
}

void SceneStationProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("theme", themeName, nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    for (int d = 0; d < ss::kNumDrums; ++d) state.setProperty ("sample" + String (d), samplePaths[(size_t) d], nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void SceneStationProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            themeName = tree.getProperty ("theme", "Black Panel").toString();
            uiScale = (float) (double) tree.getProperty ("uiScale", 1.0);
            for (int d = 0; d < ss::kNumDrums; ++d)
            {
                const String path = tree.getProperty ("sample" + String (d), "").toString();
                if (path.isNotEmpty() && File (path).existsAsFile()) loadSample (d, File (path));
            }
            apvts.replaceState (tree);
            // performance controls always start at rest
            setParam ("xTouch", 0);
            setParam ("lever", 0);
        }
}

AudioProcessorEditor* SceneStationProcessor::createEditor() { return new SceneStationEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SceneStationProcessor(); }
