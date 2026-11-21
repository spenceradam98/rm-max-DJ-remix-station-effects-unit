#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine.h"
#include "Presets.h"

class SceneStationProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    SceneStationProcessor();
    ~SceneStationProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- UI hooks (message thread) ----
    const ss::Status& getStatus() const { return engine.getStatus(); }
    void postEvent (ss::EventType type, int arg = 0);       // queued to the audio thread
    void setParam (const juce::String& id, float value);    // plain value, notifies the host
    float getParam (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    // BANK: load a WAV / AIFF for one drum; empty file = back to the built-in sound. Returns an error or "".
    juce::String loadSample (int drum, const juce::File& file);
    juce::String sampleName (int drum) const { return samplePaths[(size_t) drum].isEmpty() ? juce::String() : juce::File (samplePaths[(size_t) drum]).getFileNameWithoutExtension(); }

    juce::String themeName { "Black Panel" };
    float uiScale = 1.0f;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void timerCallback() override;
    ss::Params readParams() const;
    void handleMidi (const juce::MidiBuffer&);
    void handleMidiNote (int note, bool on, int velocity);
    void handleMidiCc (int cc, int value);
    void toggleParam (const juce::String& id);

    ss::Engine engine;
    juce::AbstractFifo fifo { 256 };
    std::array<ss::Event, 256> events;
    juce::SpinLock sampleLock;
    std::array<std::shared_ptr<const ss::Sample>, ss::kNumDrums> pendingSamples, liveSamples;
    std::array<bool, ss::kNumDrums> samplePending {};
    std::vector<std::shared_ptr<const ss::Sample>> retired;
    std::array<juce::String, ss::kNumDrums> samplePaths;
    juce::AudioFormatManager formats;
    std::atomic<double> clockSeconds { 0 };
    int lastReleaseCount = 0;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SceneStationProcessor)
};
